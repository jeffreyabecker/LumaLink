#include "modules/http/firmware/SystemController.h"

#include "modules/http/firmware/HttpBuild.h"

namespace lumalink::module::http
{

namespace
{

constexpr const char* SystemStatusComponentName = "SystemStatus";
constexpr const char* SystemControlMutationResultComponentName = "SystemControlMutationResult";
constexpr const char* HardwareSnapshotComponentName = "HardwareSnapshot";
constexpr const char* SystemRequestComponentName = "SystemRequest";

} // namespace

HandlerResult SystemController::getSystemStatus(HttpRequestContext& context) const
{
    (void)context;
    SystemStatus snapshot = service_.getSystemStatus();
    return jsonResponse<SystemStatus, SystemStatusSpec>(HttpStatus::Ok(), snapshot);
}

HandlerResult SystemController::setSystemState(HttpRequestContext& context, JsonDocument&& body) const
{
    (void)context;
    const auto request = lumalink::json::deserialize<SystemRequest, SystemRequestSpec>(body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return parserErrorResponse(request.error());
    }

    switch (request->action)
    {
        case SystemRequestAction::SetGlobalLightBrightness:
            if (!request->brightness.has_value() ||
                request->brightness.value() > service_.getSystemStatus().maxBrightness)
            {
                return problemResponse(HttpStatus::BadRequest(), "InvalidBrightnessValue",
                                       "Brightness value is required for SetGlobalLightBrightness action and must be "
                                       "within the valid range");
            }
            if (request->brightness.value() == 0)
            {
                return mutationResultResponse(service_.setGlobalLightPower(false));
            }
            return mutationResultResponse(service_.setGlobalBrightness(request->brightness.value()));
        case SystemRequestAction::Shutdown:
            return mutationResultResponse(service_.requestShutdown());
        case SystemRequestAction::Reboot:
            return mutationResultResponse(service_.requestReboot());
    }

    return internalServerErrorResponse("Unhandled system request action");
}

HandlerResult SystemController::getHardware(HttpRequestContext& context) const
{
    (void)context;
    HardwareSnapshot responseView{
        .resourcePools =
            std::vector<HardwareResourcePool>(service_.resourcePools().begin(), service_.resourcePools().end()),
        .allocations = std::vector<HardwareAllocation>(service_.allocations().begin(), service_.allocations().end()),
    };
    return jsonResponse<HardwareSnapshot, HardwareSnapshotSpec>(HttpStatus::Ok(), responseView);
}

HandlerResult SystemController::mutationResultResponse(const SystemControlMutationResult& result)
{
    HttpStatus status = HttpStatus::BadRequest();
    switch (result.outcome)
    {
        case SystemControlMutationOutcome::Updated:
            status = HttpStatus::Ok();
            break;
        case SystemControlMutationOutcome::Accepted:
            status = HttpStatus::Accepted();
            break;
        case SystemControlMutationOutcome::InvalidRequest:
            status = HttpStatus::Forbidden();
            break;
        case SystemControlMutationOutcome::Conflict:
            status = HttpStatus::Conflict();
            break;
    }

    return jsonResponse<SystemControlMutationResult, SystemControlMutationResultSpec>(status, result);
}

bool SystemController::setup(lumalink::http::server::WebServerConfig& httpConfig, openapi::OpenApiBuilder* openApi)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/system/",
            WithoutParams{[this](HttpRequestContext& context) -> HandlerResult { return getSystemStatus(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/system/", BodyWithoutParams{[this](HttpRequestContext& context, JsonDocument&& body) -> HandlerResult
                                              { return setSystemState(context, std::move(body)); }})
        .allowMethods("POST");
    if constexpr (HttpOpenApiEnabled)
    {
        if (openApi != nullptr)
        {
            if (!openApi->registerSchemaComponent<SystemStatusSpec>(SystemStatusComponentName) ||
                !openApi->registerSchemaComponent<SystemControlMutationResultSpec>(
                    SystemControlMutationResultComponentName) ||
                !openApi->registerSchemaComponent<HardwareSnapshotSpec>(HardwareSnapshotComponentName) ||
                !openApi->registerSchemaComponent<SystemRequestSpec>(SystemRequestComponentName))
            {
                return false;
            }

            openApi->addRoute(
                "/api/system/",
                [](openapi::RouteBuilder& builder)
                {
                    builder.get()
                        .operationId("getSystemStatus")
                        .summary("Get current system status")
                        .description("Retrieves the current runtime lifecycle and global light state.")
                        .jsonComponentResponse(HttpStatus::Ok(), SystemStatusComponentName, "Current system status.");

                    builder.post()
                        .operationId("setSystemState")
                        .summary("Apply a system control request")
                        .description("Adjusts global brightness or requests shutdown or reboot.")
                        .jsonComponentRequestBody(SystemRequestComponentName)
                        .jsonComponentResponse(HttpStatus::Ok(), SystemControlMutationResultComponentName,
                                               "System state updated.")
                        .jsonComponentResponse(HttpStatus::Accepted(), SystemControlMutationResultComponentName,
                                               "System request accepted.")
                        .jsonComponentResponse(HttpStatus::Forbidden(), SystemControlMutationResultComponentName,
                                               "System request rejected.")
                        .jsonComponentResponse(HttpStatus::Conflict(), SystemControlMutationResultComponentName,
                                               "System request conflicted.")
                        // this should be oneof<error,ProblemResponseSpec> but copilot removed that for some reason
                        .jsonResponse<lumalink::json::spec::error>(HttpStatus::BadRequest(),
                                                                   "System request body could not be parsed.")
                        .internalServerErrorResponse(
                            "An unexpected error occurred while processing the system request.");
                });
        }
    }

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/system/hardware",
            WithoutParams{[this](HttpRequestContext& context) -> HandlerResult { return getHardware(context); }})
        .allowMethods("GET");
    if constexpr (HttpOpenApiEnabled)
    {
        if (openApi != nullptr)
        {
            openApi->addRoute("/api/system/hardware",
                              [](openapi::RouteBuilder& builder)
                              {
                                  builder.get()
                                      .operationId("getHardwareSnapshot")
                                      .summary("Get current hardware allocation state")
                                      .description("Returns hardware resource pools and their current allocations.")
                                      .jsonComponentResponse(HttpStatus::Ok(), HardwareSnapshotComponentName,
                                                             "Current hardware allocation snapshot.");
                              });
        }
    }

    return true;
}

} // namespace lumalink::module::http