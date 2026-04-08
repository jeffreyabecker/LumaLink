#include "modules/http/firmware/HttpSystemController.h"

#include "modules/http/firmware/HttpCommonSerialization.h"
#include "modules/http/firmware/HttpOpenApiSupport.h"
#include "modules/http/firmware/HttpSystemJsonSpecs.h"

#include <lumalink/http/routing/HandlerMatcher.h>

namespace lumalink
{

namespace
{

using HttpRequestContext = lumalink::http::core::HttpRequestContext;
using GetWithoutParams = lumalink::http::handlers::GetRequest::InvocationWithoutParams;
using JsonWithoutParams = lumalink::http::handlers::Json::InvocationWithoutParams;

using namespace http_common_serialization;

constexpr const char* SystemSchemasJson = R"json({
    "RuntimeStatusResponse": {"type": "object", "required": ["schemaVersion", "stateVersion", "lifecycleState", "ready", "degraded", "millisecondsPerTick", "degradedReasons"], "properties": {"schemaVersion": {"type": "integer", "minimum": 1}, "stateVersion": {"type": "integer", "minimum": 0}, "lifecycleState": {"type": "string"}, "ready": {"type": "boolean"}, "degraded": {"type": "boolean"}, "millisecondsPerTick": {"type": "integer", "minimum": 0}, "degradedReasons": {"type": "array", "items": {"type": "string"}}}},
    "BrightnessRange": {"type": "object", "required": ["min", "max"], "properties": {"min": {"type": "integer", "minimum": 0}, "max": {"type": "integer", "minimum": 0}}},
    "GlobalLightSnapshot": {"type": "object", "required": ["schemaVersion", "stateVersion", "power", "brightness", "brightnessRange"], "properties": {"schemaVersion": {"type": "integer", "minimum": 1}, "stateVersion": {"type": "integer", "minimum": 0}, "power": {"type": "string", "enum": ["on", "off"]}, "brightness": {"type": "integer", "minimum": 0, "maximum": 255}, "brightnessRange": {"$ref": "#/components/schemas/BrightnessRange"}}},
    "GlobalLightPowerRequest": {"type": "object", "required": ["state"], "properties": {"state": {"type": "string", "enum": ["on", "off"]}}},
    "GlobalBrightnessRequest": {"type": "object", "required": ["brightness"], "properties": {"brightness": {"type": "integer", "minimum": 0, "maximum": 255}}},
    "HardwareResourcePool": {"type": "object", "required": ["resourceType", "totalCount", "allocatedCount", "availableCount", "individuallyAddressable"], "properties": {"resourceType": {"type": "string"}, "totalCount": {"type": "integer", "minimum": 0}, "allocatedCount": {"type": "integer", "minimum": 0}, "availableCount": {"type": "integer", "minimum": 0}, "individuallyAddressable": {"type": "boolean"}}},
    "HardwareAllocation": {"type": "object", "required": ["resourceType", "index", "owner", "ownerKey", "purpose"], "properties": {"resourceType": {"type": "string"}, "index": {"type": "integer", "minimum": 0}, "owner": {"type": "string"}, "ownerKey": {"type": "string"}, "purpose": {"type": "string"}}},
    "HardwareSnapshotResponse": {"type": "object", "required": ["schemaVersion", "stateVersion", "resourcePools", "allocations"], "properties": {"schemaVersion": {"type": "integer", "minimum": 1}, "stateVersion": {"type": "integer", "minimum": 0}, "resourcePools": {"type": "array", "items": {"$ref": "#/components/schemas/HardwareResourcePool"}}, "allocations": {"type": "array", "items": {"$ref": "#/components/schemas/HardwareAllocation"}}}}
})json";

[[nodiscard]] bool registerSystemOpenApiSchemas(IHttpOpenApiAccessor& accessor)
{
    return http_openapi_support::registerCommonSchemas(accessor) &&
           http_openapi_support::registerSchemaComponents(accessor, SystemSchemasJson);
}

[[nodiscard]] http_system_json::GlobalLightSnapshot makeGlobalLightSnapshot(const SystemGlobalLightView& view)
{
    return http_system_json::GlobalLightSnapshot{
        .schemaVersion = HttpApiSchemaVersion,
        .stateVersion = view.stateVersion,
        .power = view.power ? "on" : "off",
        .brightness = view.brightness,
        .brightnessRange = http_system_json::BrightnessRange{},
    };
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

HttpSystemController::HttpSystemController(const SystemControlService& service) : service_(service)
{
}

lumalink::http::handlers::HandlerResult HttpSystemController::getRuntimeStatus() const
{
    const RuntimeControlSnapshot snapshot = service_.getRuntimeStatus();

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_system_json::RuntimeStatusResponseSpec>(snapshot, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Runtime status response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpSystemController::requestShutdown() const
{
    const SystemControlMutationResult result = service_.requestShutdown();
    if (result.outcome != SystemControlMutationOutcome::Accepted)
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Runtime shutdown request was rejected");
    }

    return acceptedResponse(result.stateVersion, result.previousStateVersion);
}

lumalink::http::handlers::HandlerResult HttpSystemController::requestReboot() const
{
    const SystemControlMutationResult result = service_.requestReboot();
    if (result.outcome != SystemControlMutationOutcome::Accepted)
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "System reboot request was rejected");
    }

    return acceptedResponse(result.stateVersion, result.previousStateVersion);
}

lumalink::http::handlers::HandlerResult HttpSystemController::getGlobalLight() const
{
    const http_system_json::GlobalLightSnapshot snapshot = makeGlobalLightSnapshot(service_.getGlobalLight());

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_system_json::GlobalLightSnapshotSpec>(snapshot, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Global-light response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpSystemController::setGlobalLightPower(JsonDocument&& body) const
{
    const std::string requestedState = body["state"] | "";
    if (requestedState != "on" && requestedState != "off")
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Field 'state' must be 'on' or 'off'");
    }

    const SystemControlMutationResult result = service_.setGlobalLightPower(requestedState == "on");
    if (result.outcome == SystemControlMutationOutcome::Conflict)
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Global-light power update was rejected");
    }

    const http_system_json::GlobalLightSnapshot snapshot = makeGlobalLightSnapshot(service_.getGlobalLight());

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_system_json::GlobalLightSnapshotSpec>(snapshot, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Global-light response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpSystemController::setGlobalBrightness(JsonDocument&& body) const
{
    if (body["brightness"].isNull())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Field 'brightness' is required");
    }

    const int32_t brightness = body["brightness"] | -1;
    const SystemControlMutationResult result =
        service_.setGlobalBrightness(brightness < 0 ? 256U : static_cast<uint32_t>(brightness));
    if (result.outcome == SystemControlMutationOutcome::InvalidRequest)
    {
        const std::string message =
            "Field 'brightness' must be an integer from 0 to " + std::to_string(lw::Color::MaxComponent);
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request", message);
    }

    if (result.outcome == SystemControlMutationOutcome::Conflict)
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Global brightness update was rejected");
    }

    const http_system_json::GlobalLightSnapshot snapshot = makeGlobalLightSnapshot(service_.getGlobalLight());

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_system_json::GlobalLightSnapshotSpec>(snapshot, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Global-light response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

lumalink::http::handlers::HandlerResult HttpSystemController::getHardware() const
{
    http_system_json::HardwareSnapshotResponse responseView;
    responseView.schemaVersion = HttpApiSchemaVersion;
    responseView.stateVersion = static_cast<uint32_t>(service_.allocations().size());
    responseView.resourcePools.reserve(service_.resourcePools().size());
    for (const HardwareResourcePool& pool : service_.resourcePools())
    {
        responseView.resourcePools.push_back(http_system_json::HardwareResourcePoolView{
            .resourceType = hardwareResourceTypeName(pool.type),
            .totalCount = pool.totalCount,
            .allocatedCount = service_.allocatedCount(pool.type),
            .availableCount = service_.availableCount(pool.type),
            .individuallyAddressable = pool.individuallyAddressable,
        });
    }

    responseView.allocations.reserve(service_.allocations().size());
    for (const HardwareAllocation& allocation : service_.allocations())
    {
        responseView.allocations.push_back(http_system_json::HardwareAllocationView{
            .resourceType = hardwareResourceTypeName(allocation.type),
            .index = allocation.index,
            .owner = hardwareOwnerName(allocation.owner),
            .ownerKey = std::string(allocation.ownerKey.data()),
            .purpose = std::string(allocation.purpose.data()),
        });
    }

    JsonDocument response;
    const auto encoded =
        lumalink::json::serialize<http_system_json::HardwareSnapshotResponseSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Hardware response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

bool HttpSystemController::registerRoutes(lumalink::http::server::WebServerConfig& httpConfig)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/system/runtime",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->getRuntimeStatus(); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/system/runtime/shutdown",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->requestShutdown(); }})
        .allowMethods("POST");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/system/reboot",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->requestReboot(); }})
        .allowMethods("POST");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/system/global-light",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->getGlobalLight(); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/system/global-light/power",
            JsonWithoutParams{
                [this](HttpRequestContext&, JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                { return this->setGlobalLightPower(std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/system/global-light/brightness",
            JsonWithoutParams{
                [this](HttpRequestContext&, JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                { return this->setGlobalBrightness(std::move(body)); }})
        .allowMethods("PUT");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/system/hardware",
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->getHardware(); }})
        .allowMethods("GET");

    return true;
}

bool HttpSystemController::registerOpenApi(IHttpOpenApiAccessor* accessor) const
{
    if (accessor == nullptr)
    {
        return false;
    }

    const bool schemasOk = registerSystemOpenApiSchemas(*accessor);

    JsonDocument runtimeDoc;
    JsonObject runtimeRoot = runtimeDoc.to<JsonObject>();
    JsonObject getRuntimeGet = runtimeRoot["get"].to<JsonObject>();
    getRuntimeGet["operationId"] = "getSystemRuntimeStatus";
    getRuntimeGet["summary"] = "Get runtime status.";
    http_openapi_support::addJsonResponse(getRuntimeGet, "200", "Runtime status response.", "RuntimeStatusResponse");

    JsonDocument shutdownDoc;
    JsonObject shutdownRoot = shutdownDoc.to<JsonObject>();
    JsonObject shutdownPost = shutdownRoot["post"].to<JsonObject>();
    shutdownPost["operationId"] = "requestSystemRuntimeShutdown";
    shutdownPost["summary"] = "Request orderly runtime shutdown.";
    http_openapi_support::addJsonResponse(shutdownPost, "202", "Shutdown request accepted.", "AcceptedEnvelope");
    http_openapi_support::addProblemResponse(shutdownPost, "409", "Shutdown request conflict.");

    JsonDocument rebootDoc;
    JsonObject rebootRoot = rebootDoc.to<JsonObject>();
    JsonObject rebootPost = rebootRoot["post"].to<JsonObject>();
    rebootPost["operationId"] = "requestSystemReboot";
    rebootPost["summary"] = "Request device reboot.";
    http_openapi_support::addJsonResponse(rebootPost, "202", "Reboot request accepted.", "AcceptedEnvelope");
    http_openapi_support::addProblemResponse(rebootPost, "409", "Reboot request conflict.");

    JsonDocument globalLightDoc;
    JsonObject globalLightRoot = globalLightDoc.to<JsonObject>();
    JsonObject globalLightGet = globalLightRoot["get"].to<JsonObject>();
    globalLightGet["operationId"] = "getSystemGlobalLight";
    globalLightGet["summary"] = "Get global light state.";
    http_openapi_support::addJsonResponse(globalLightGet, "200", "Global light snapshot.", "GlobalLightSnapshot");

    JsonDocument globalLightPowerDoc;
    JsonObject globalLightPowerRoot = globalLightPowerDoc.to<JsonObject>();
    JsonObject globalLightPowerPut = globalLightPowerRoot["put"].to<JsonObject>();
    globalLightPowerPut["operationId"] = "setSystemGlobalLightPower";
    globalLightPowerPut["summary"] = "Set global light power state.";
    http_openapi_support::addJsonRequestBody(globalLightPowerPut, "GlobalLightPowerRequest");
    http_openapi_support::addJsonResponse(globalLightPowerPut, "200", "Updated global light snapshot.",
                                          "GlobalLightSnapshot");
    http_openapi_support::addProblemResponse(globalLightPowerPut, "400", "Invalid global light power request.");
    http_openapi_support::addProblemResponse(globalLightPowerPut, "409", "Global light power conflict.");

    JsonDocument globalBrightnessDoc;
    JsonObject globalBrightnessRoot = globalBrightnessDoc.to<JsonObject>();
    JsonObject globalBrightnessPut = globalBrightnessRoot["put"].to<JsonObject>();
    globalBrightnessPut["operationId"] = "setSystemGlobalBrightness";
    globalBrightnessPut["summary"] = "Set global brightness.";
    http_openapi_support::addJsonRequestBody(globalBrightnessPut, "GlobalBrightnessRequest");
    http_openapi_support::addJsonResponse(globalBrightnessPut, "200", "Updated global light snapshot.",
                                          "GlobalLightSnapshot");
    http_openapi_support::addProblemResponse(globalBrightnessPut, "400", "Invalid global brightness request.");
    http_openapi_support::addProblemResponse(globalBrightnessPut, "409", "Global brightness conflict.");

    JsonDocument hardwareDoc;
    JsonObject hardwareRoot = hardwareDoc.to<JsonObject>();
    JsonObject hardwareGet = hardwareRoot["get"].to<JsonObject>();
    hardwareGet["operationId"] = "getSystemHardware";
    hardwareGet["summary"] = "Get hardware resource availability.";
    http_openapi_support::addJsonResponse(hardwareGet, "200", "Hardware resource snapshot.",
                                          "HardwareSnapshotResponse");

    const bool runtimeOk = accessor->registerRoute("/api/system/runtime", runtimeDoc);
    const bool shutdownOk = accessor->registerRoute("/api/system/runtime/shutdown", shutdownDoc);
    const bool rebootOk = accessor->registerRoute("/api/system/reboot", rebootDoc);
    const bool globalLightOk = accessor->registerRoute("/api/system/global-light", globalLightDoc);
    const bool globalLightPowerOk = accessor->registerRoute("/api/system/global-light/power", globalLightPowerDoc);
    const bool globalBrightnessOk = accessor->registerRoute("/api/system/global-light/brightness", globalBrightnessDoc);
    const bool hardwareOk = accessor->registerRoute("/api/system/hardware", hardwareDoc);
    return schemasOk && runtimeOk && shutdownOk && rebootOk && globalLightOk && globalLightPowerOk &&
           globalBrightnessOk && hardwareOk;
}

} // namespace lumalink