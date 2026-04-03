#include "modules/http/firmware/HttpSystemController.h"

#include "modules/http/firmware/HttpCommonSerialization.h"

#include <httpadv/v1/routing/HandlerMatcher.h>

namespace PicoLED
{

namespace
{

using HttpRequestContext = httpadv::v1::core::HttpRequestContext;
using GetWithoutParams = HttpServerAdvanced::GetRequest::InvocationWithoutParams;
using JsonWithoutParams = HttpServerAdvanced::Json::InvocationWithoutParams;

using namespace HttpCommonSerialization;

void writeGlobalLightSnapshot(JsonObject root, const HttpSystemGlobalLightView& view)
{
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = view.stateVersion;
    root["power"] = view.power ? "on" : "off";
    root["brightness"] = view.brightness;
    JsonObject range = root["brightnessRange"].to<JsonObject>();
    range["min"] = 0;
    range["max"] = Color::MaxComponent;
}

const char* hardwareResourceTypeName(const HardwareResourceType type)
{
    switch (type)
    {
        case HardwareResourceType::GpioPin:
            return "gpioPin";
        case HardwareResourceType::PioUnit:
            return "pioUnit";
        case HardwareResourceType::PioStateMachine:
            return "pioStateMachine";
        case HardwareResourceType::DmaChannel:
            return "dmaChannel";
        case HardwareResourceType::SpiBus:
            return "spiBus";
        case HardwareResourceType::I2cBus:
            return "i2cBus";
        case HardwareResourceType::Uart:
            return "uart";
        case HardwareResourceType::PwmSlice:
            return "pwmSlice";
    }

    return "gpioPin";
}

const char* hardwareOwnerName(const HardwareOwner owner)
{
    switch (owner)
    {
        case HardwareOwner::ConfigurationManager:
            return "configurationManager";
        case HardwareOwner::HardwareManager:
            return "hardwareManager";
        case HardwareOwner::App:
            return "app";
        case HardwareOwner::PaletteCatalogStore:
            return "paletteCatalogStore";
        case HardwareOwner::RenderingManager:
            return "renderingManager";
        case HardwareOwner::RenderPipeline:
            return "renderPipeline";
        case HardwareOwner::SerialAdapter:
            return "serialAdapter";
        case HardwareOwner::HttpAdapter:
            return "httpAdapter";
        case HardwareOwner::DdpAdapter:
            return "ddpAdapter";
        case HardwareOwner::Cyw43WifiStack:
            return "cyw43WifiStack";
        case HardwareOwner::ModuleInstance:
            return "moduleInstance";
        case HardwareOwner::OutputInstance:
            return "outputInstance";
        case HardwareOwner::SystemComponent:
            return "systemComponent";
    }

    return "systemComponent";
}

} // namespace

HttpSystemController::HttpSystemController(const HttpSystemService& service) : service_(service)
{
}

HttpServerAdvanced::HandlerResult HttpSystemController::getRuntimeStatus() const
{
    const RuntimeControlSnapshot snapshot = service_.getRuntimeStatus();
    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = snapshot.schemaVersion;
    root["stateVersion"] = snapshot.stateVersion;
    root["lifecycleState"] = snapshot.lifecycleState;
    root["ready"] = snapshot.ready;
    root["degraded"] = snapshot.degraded;
    root["millisecondsPerTick"] = snapshot.millisecondsPerTick;
    JsonArray degradedReasons = root["degradedReasons"].to<JsonArray>();
    for (const std::string& reason : snapshot.degradedReasons)
    {
        degradedReasons.add(reason);
    }

    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

HttpServerAdvanced::HandlerResult HttpSystemController::requestShutdown() const
{
    const HttpSystemMutationResult result = service_.requestShutdown();
    if (result.outcome != HttpSystemMutationOutcome::Accepted)
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                               "Runtime shutdown request was rejected");
    }

    return acceptedResponse(result.stateVersion, result.previousStateVersion);
}

HttpServerAdvanced::HandlerResult HttpSystemController::requestReboot() const
{
    const HttpSystemMutationResult result = service_.requestReboot();
    if (result.outcome != HttpSystemMutationOutcome::Accepted)
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                               "System reboot request was rejected");
    }

    return acceptedResponse(result.stateVersion, result.previousStateVersion);
}

HttpServerAdvanced::HandlerResult HttpSystemController::getGlobalLight() const
{
    JsonDocument response;
    writeGlobalLightSnapshot(response.to<JsonObject>(), service_.getGlobalLight());
    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

HttpServerAdvanced::HandlerResult HttpSystemController::setGlobalLightPower(JsonDocument&& body) const
{
    const std::string requestedState = body["state"] | "";
    if (requestedState != "on" && requestedState != "off")
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                               "Field 'state' must be 'on' or 'off'");
    }

    const HttpSystemMutationResult result = service_.setGlobalLightPower(requestedState == "on");
    if (result.outcome == HttpSystemMutationOutcome::Conflict)
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                               "Global-light power update was rejected");
    }

    JsonDocument response;
    writeGlobalLightSnapshot(response.to<JsonObject>(), service_.getGlobalLight());
    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

HttpServerAdvanced::HandlerResult HttpSystemController::setGlobalBrightness(JsonDocument&& body) const
{
    if (body["brightness"].isNull())
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request",
                               "Field 'brightness' is required");
    }

    const int32_t brightness = body["brightness"] | -1;
    const HttpSystemMutationResult result =
        service_.setGlobalBrightness(brightness < 0 ? 256U : static_cast<uint32_t>(brightness));
    if (result.outcome == HttpSystemMutationOutcome::InvalidRequest)
    {
        const std::string message =
            "Field 'brightness' must be an integer from 0 to " + std::to_string(Color::MaxComponent);
        return problemResponse(HttpServerAdvanced::HttpStatus::BadRequest(), "invalid_request", message);
    }

    if (result.outcome == HttpSystemMutationOutcome::Conflict)
    {
        return problemResponse(HttpServerAdvanced::HttpStatus::Conflict(), "conflict",
                               "Global brightness update was rejected");
    }

    JsonDocument response;
    writeGlobalLightSnapshot(response.to<JsonObject>(), service_.getGlobalLight());
    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

HttpServerAdvanced::HandlerResult HttpSystemController::getHardware() const
{
    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["stateVersion"] = service_.allocations().size();

    JsonArray pools = root["resourcePools"].to<JsonArray>();
    for (const HardwareResourcePool& pool : service_.resourcePools())
    {
        JsonObject item = pools.add<JsonObject>();
        item["resourceType"] = hardwareResourceTypeName(pool.type);
        item["totalCount"] = pool.totalCount;
        item["allocatedCount"] = service_.allocatedCount(pool.type);
        item["availableCount"] = service_.availableCount(pool.type);
        item["individuallyAddressable"] = pool.individuallyAddressable;
    }

    JsonArray allocations = root["allocations"].to<JsonArray>();
    for (const HardwareAllocation& allocation : service_.allocations())
    {
        JsonObject item = allocations.add<JsonObject>();
        item["resourceType"] = hardwareResourceTypeName(allocation.type);
        item["index"] = allocation.index;
        item["owner"] = hardwareOwnerName(allocation.owner);
        item["ownerKey"] = allocation.ownerKey.data();
        item["purpose"] = allocation.purpose.data();
    }

    return jsonResponse(HttpServerAdvanced::HttpStatus::Ok(), std::move(response));
}

bool HttpSystemController::registerRoutes(HttpServerConfig& httpConfig)
{
    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            "/api/system/runtime", GetWithoutParams([this](HttpRequestContext&) { return getRuntimeStatus(); }))
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>("/api/system/runtime/shutdown",
                                            GetWithoutParams([this](HttpRequestContext&) { return requestShutdown(); }))
        .allowMethods("POST");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>("/api/system/reboot",
                                            GetWithoutParams([this](HttpRequestContext&) { return requestReboot(); }))
        .allowMethods("POST");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>("/api/system/global-light",
                                            GetWithoutParams([this](HttpRequestContext&) { return getGlobalLight(); }))
        .allowMethods("GET");

    httpConfig
        .on<HttpServerAdvanced::Json>("/api/system/global-light/power",
                                      JsonWithoutParams([this](HttpRequestContext&, JsonDocument&& body)
                                                        { return setGlobalLightPower(std::move(body)); }))
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::Json>("/api/system/global-light/brightness",
                                      JsonWithoutParams([this](HttpRequestContext&, JsonDocument&& body)
                                                        { return setGlobalBrightness(std::move(body)); }))
        .allowMethods("PUT");

    httpConfig
        .on<HttpServerAdvanced::GetRequest>("/api/system/hardware",
                                            GetWithoutParams([this](HttpRequestContext&) { return getHardware(); }))
        .allowMethods("GET");

    return true;
}

bool HttpSystemController::registerOpenApi(IHttpOpenApiAccessor* accessor) const
{
    if (accessor == nullptr)
    {
        return false;
    }

    JsonDocument runtimeDoc;
    JsonObject runtimeRoot = runtimeDoc.to<JsonObject>();
    JsonObject getRuntimeGet = runtimeRoot["get"].to<JsonObject>();
    getRuntimeGet["operationId"] = "getSystemRuntimeStatus";
    getRuntimeGet["summary"] = "Get runtime status.";

    JsonDocument shutdownDoc;
    JsonObject shutdownRoot = shutdownDoc.to<JsonObject>();
    JsonObject shutdownPost = shutdownRoot["post"].to<JsonObject>();
    shutdownPost["operationId"] = "requestSystemRuntimeShutdown";
    shutdownPost["summary"] = "Request orderly runtime shutdown.";

    JsonDocument rebootDoc;
    JsonObject rebootRoot = rebootDoc.to<JsonObject>();
    JsonObject rebootPost = rebootRoot["post"].to<JsonObject>();
    rebootPost["operationId"] = "requestSystemReboot";
    rebootPost["summary"] = "Request device reboot.";

    JsonDocument globalLightDoc;
    JsonObject globalLightRoot = globalLightDoc.to<JsonObject>();
    JsonObject globalLightGet = globalLightRoot["get"].to<JsonObject>();
    globalLightGet["operationId"] = "getSystemGlobalLight";
    globalLightGet["summary"] = "Get global light state.";

    JsonDocument globalLightPowerDoc;
    JsonObject globalLightPowerRoot = globalLightPowerDoc.to<JsonObject>();
    JsonObject globalLightPowerPut = globalLightPowerRoot["put"].to<JsonObject>();
    globalLightPowerPut["operationId"] = "setSystemGlobalLightPower";
    globalLightPowerPut["summary"] = "Set global light power state.";
    globalLightPowerPut["requestBody"].to<JsonObject>()["required"] = true;

    JsonDocument globalBrightnessDoc;
    JsonObject globalBrightnessRoot = globalBrightnessDoc.to<JsonObject>();
    JsonObject globalBrightnessPut = globalBrightnessRoot["put"].to<JsonObject>();
    globalBrightnessPut["operationId"] = "setSystemGlobalBrightness";
    globalBrightnessPut["summary"] = "Set global brightness.";
    globalBrightnessPut["requestBody"].to<JsonObject>()["required"] = true;

    JsonDocument hardwareDoc;
    JsonObject hardwareRoot = hardwareDoc.to<JsonObject>();
    JsonObject hardwareGet = hardwareRoot["get"].to<JsonObject>();
    hardwareGet["operationId"] = "getSystemHardware";
    hardwareGet["summary"] = "Get hardware resource availability.";

    const bool runtimeOk = accessor->registerRoute("/api/system/runtime", runtimeDoc);
    const bool shutdownOk = accessor->registerRoute("/api/system/runtime/shutdown", shutdownDoc);
    const bool rebootOk = accessor->registerRoute("/api/system/reboot", rebootDoc);
    const bool globalLightOk = accessor->registerRoute("/api/system/global-light", globalLightDoc);
    const bool globalLightPowerOk = accessor->registerRoute("/api/system/global-light/power", globalLightPowerDoc);
    const bool globalBrightnessOk = accessor->registerRoute("/api/system/global-light/brightness", globalBrightnessDoc);
    const bool hardwareOk = accessor->registerRoute("/api/system/hardware", hardwareDoc);
    return runtimeOk && shutdownOk && rebootOk && globalLightOk && globalLightPowerOk && globalBrightnessOk &&
           hardwareOk;
}

} // namespace PicoLED