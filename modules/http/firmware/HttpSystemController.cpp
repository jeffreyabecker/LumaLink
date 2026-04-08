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

template <typename TValue, typename TSpec>
[[nodiscard]] std::optional<TValue> deserializeBody(const JsonVariantConst source)
{
    const auto decoded = lumalink::json::deserialize<TValue, TSpec>(source);
    if (!decoded.has_value())
    {
        return std::nullopt;
    }

    return *decoded;
}

constexpr const char* SystemSchemasJson = R"json({
    "RuntimeStatusResponse": {"type": "object", "required": ["lifecycleState", "ready", "degraded", "millisecondsPerTick", "degradedReasons"], "properties": {"lifecycleState": {"type": "string"}, "ready": {"type": "boolean"}, "degraded": {"type": "boolean"}, "millisecondsPerTick": {"type": "integer", "minimum": 0}, "degradedReasons": {"type": "array", "items": {"type": "string"}}}},
    "BrightnessRange": {"type": "object", "required": ["min", "max"], "properties": {"min": {"type": "integer", "minimum": 0}, "max": {"type": "integer", "minimum": 0}}},
    "GlobalLightSnapshot": {"type": "object", "required": ["power", "brightness", "brightnessRange"], "properties": {"power": {"type": "string", "enum": ["on", "off"]}, "brightness": {"type": "integer", "minimum": 0, "maximum": 255}, "brightnessRange": {"$ref": "#/components/schemas/BrightnessRange"}}},
    "GlobalLightPowerRequest": {"type": "object", "required": ["state"], "properties": {"state": {"type": "string", "enum": ["on", "off"]}}},
    "GlobalBrightnessRequest": {"type": "object", "required": ["brightness"], "properties": {"brightness": {"type": "integer", "minimum": 0, "maximum": 255}}},
    "HardwareResourcePool": {"type": "object", "required": ["resourceType", "totalCount", "allocatedCount", "availableCount", "individuallyAddressable"], "properties": {"resourceType": {"type": "string"}, "totalCount": {"type": "integer", "minimum": 0}, "allocatedCount": {"type": "integer", "minimum": 0}, "availableCount": {"type": "integer", "minimum": 0}, "individuallyAddressable": {"type": "boolean"}}},
    "HardwareAllocation": {"type": "object", "required": ["resourceType", "index", "owner", "ownerKey", "purpose"], "properties": {"resourceType": {"type": "string"}, "index": {"type": "integer", "minimum": 0}, "owner": {"type": "string"}, "ownerKey": {"type": "string"}, "purpose": {"type": "string"}}},
    "HardwareSnapshot": {"type": "object", "required": ["resourcePools", "allocations"], "properties": {"resourcePools": {"type": "array", "items": {"$ref": "#/components/schemas/HardwareResourcePool"}}, "allocations": {"type": "array", "items": {"$ref": "#/components/schemas/HardwareAllocation"}}}}
})json";

[[nodiscard]] bool registerSystemOpenApiSchemas(http::openapi::OpenApiBuilder& accessor)
{
    return http_openapi_support::registerCommonSchemas(accessor) &&
           http_openapi_support::registerSchemaComponents(accessor, SystemSchemasJson);
}

[[nodiscard]] http_system_json::GlobalLightSnapshot makeGlobalLightSnapshot(const SystemGlobalLightView& view)
{
    return http_system_json::GlobalLightSnapshot{
        .power = view.power ? "on" : "off",
        .brightness = view.brightness,
        .brightnessRange = http_system_json::BrightnessRange{},
    };
}

[[nodiscard]] http_system_json::RuntimeStatusView makeRuntimeStatusView(const RuntimeControlSnapshot& snapshot)
{
    return http_system_json::RuntimeStatusView{
        .lifecycleState = snapshot.lifecycleState,
        .ready = snapshot.ready,
        .degraded = snapshot.degraded,
        .millisecondsPerTick = snapshot.millisecondsPerTick,
        .degradedReasons = snapshot.degradedReasons,
    };
}

} // namespace

HttpSystemController::HttpSystemController(const SystemControlService& service) : service_(service)
{
}

lumalink::http::handlers::HandlerResult HttpSystemController::getRuntimeStatus() const
{
    const http_system_json::RuntimeStatusView snapshot = makeRuntimeStatusView(service_.getRuntimeStatus());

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

    return acceptedResponse();
}

lumalink::http::handlers::HandlerResult HttpSystemController::requestReboot() const
{
    const SystemControlMutationResult result = service_.requestReboot();
    if (result.outcome != SystemControlMutationOutcome::Accepted)
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "System reboot request was rejected");
    }

    return acceptedResponse();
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
    const auto request =
        deserializeBody<http_system_json::GlobalLightPowerRequest, http_system_json::GlobalLightPowerRequestSpec>(
            body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Request body must be a valid GlobalLightPowerRequest payload");
    }

    const std::string& requestedState = request->state;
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
    const auto request =
        deserializeBody<http_system_json::GlobalBrightnessRequest, http_system_json::GlobalBrightnessRequestSpec>(
            body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Request body must be a valid GlobalBrightnessRequest payload");
    }

    const SystemControlMutationResult result = service_.setGlobalBrightness(request->brightness);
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
    http_system_json::HardwareSnapshot responseView;
    responseView.resourcePools.reserve(service_.resourcePools().size());
    for (const HardwareResourcePool& pool : service_.resourcePools())
    {
        responseView.resourcePools.push_back(http_system_json::HardwareResourcePoolView{
            .resourceType = pool.type,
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
            .resourceType = allocation.type,
            .index = allocation.index,
            .owner = allocation.owner,
            .ownerKey = std::string(allocation.ownerKey.data()),
            .purpose = std::string(allocation.purpose.data()),
        });
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<http_system_json::HardwareSnapshotSpec>(responseView, response);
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

bool HttpSystemController::registerOpenApi(http::openapi::OpenApiBuilder* accessor) const
{
    if (accessor == nullptr)
    {
        return false;
    }

    const bool schemasOk = registerSystemOpenApiSchemas(*accessor);

    http::openapi::RouteBuilder runtimeRoute(*accessor, "/api/system/runtime");
    runtimeRoute.get()
        .operationId("getSystemRuntimeStatus")
        .summary("Get runtime status.")
        .okJson("Runtime status response.", "RuntimeStatusResponse");

    http::openapi::RouteBuilder shutdownRoute(*accessor, "/api/system/runtime/shutdown");
    shutdownRoute.post()
        .operationId("requestSystemRuntimeShutdown")
        .summary("Request orderly runtime shutdown.")
        .acceptedOutcome("Shutdown request accepted.")
        .conflictProblem("Shutdown request conflict.");

    http::openapi::RouteBuilder rebootRoute(*accessor, "/api/system/reboot");
    rebootRoute.post()
        .operationId("requestSystemReboot")
        .summary("Request device reboot.")
        .acceptedOutcome("Reboot request accepted.")
        .conflictProblem("Reboot request conflict.");

    http::openapi::RouteBuilder globalLightRoute(*accessor, "/api/system/global-light");
    globalLightRoute.get()
        .operationId("getSystemGlobalLight")
        .summary("Get global light state.")
        .okJson("Global light snapshot.", "GlobalLightSnapshot");

    http::openapi::RouteBuilder globalLightPowerRoute(*accessor, "/api/system/global-light/power");
    globalLightPowerRoute.put()
        .operationId("setSystemGlobalLightPower")
        .summary("Set global light power state.")
        .jsonRequestBody("GlobalLightPowerRequest")
        .okJson("Updated global light snapshot.", "GlobalLightSnapshot")
        .badRequestProblem("Invalid global light power request.")
        .conflictProblem("Global light power conflict.");

    http::openapi::RouteBuilder globalBrightnessRoute(*accessor, "/api/system/global-light/brightness");
    globalBrightnessRoute.put()
        .operationId("setSystemGlobalBrightness")
        .summary("Set global brightness.")
        .jsonRequestBody("GlobalBrightnessRequest")
        .okJson("Updated global light snapshot.", "GlobalLightSnapshot")
        .badRequestProblem("Invalid global brightness request.")
        .conflictProblem("Global brightness conflict.");

    http::openapi::RouteBuilder hardwareRoute(*accessor, "/api/system/hardware");
    hardwareRoute.get()
        .operationId("getSystemHardware")
        .summary("Get hardware resource availability.")
        .okJson("Hardware resource snapshot.", "HardwareSnapshot");

    const bool runtimeOk = runtimeRoute.registerRoute();
    const bool shutdownOk = shutdownRoute.registerRoute();
    const bool rebootOk = rebootRoute.registerRoute();
    const bool globalLightOk = globalLightRoute.registerRoute();
    const bool globalLightPowerOk = globalLightPowerRoute.registerRoute();
    const bool globalBrightnessOk = globalBrightnessRoute.registerRoute();
    const bool hardwareOk = hardwareRoute.registerRoute();
    return schemasOk && runtimeOk && shutdownOk && rebootOk && globalLightOk && globalLightPowerOk &&
           globalBrightnessOk && hardwareOk;
}

} // namespace lumalink