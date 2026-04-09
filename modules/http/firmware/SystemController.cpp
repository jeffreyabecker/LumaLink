#include "modules/http/firmware/SystemController.h"

namespace lumalink::module::http
{

namespace
{

using GetWithoutParams = lumalink::http::handlers::GetRequest::InvocationWithoutParams;
using JsonWithoutParams = lumalink::http::handlers::Json::InvocationWithoutParams;

} // namespace

HandlerResult SystemController::getSystemStatus(HttpRequestContext& context) const
{
    (void)context;
    SystemStatus snapshot = service_.getSystemStatus();
    return jsonResponse<SystemStatus, SystemStatusSpec>(lumalink::http::core::HttpStatus::Ok(), snapshot);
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
                return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "InvalidBrightnessValue",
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
    return jsonResponse<HardwareSnapshot, HardwareSnapshotSpec>(lumalink::http::core::HttpStatus::Ok(), responseView);
}

HandlerResult SystemController::mutationResultResponse(const SystemControlMutationResult& result)
{
    lumalink::http::core::HttpStatus status = lumalink::http::core::HttpStatus::BadRequest();
    switch (result.outcome)
    {
        case SystemControlMutationOutcome::Updated:
            status = lumalink::http::core::HttpStatus::Ok();
            break;
        case SystemControlMutationOutcome::Accepted:
            status = lumalink::http::core::HttpStatus::Accepted();
            break;
        case SystemControlMutationOutcome::InvalidRequest:
            status = lumalink::http::core::HttpStatus::Forbidden();
            break;
        case SystemControlMutationOutcome::Conflict:
            status = lumalink::http::core::HttpStatus::Conflict();
            break;
    }

    return jsonResponse<SystemControlMutationResult, SystemControlMutationResultSpec>(status, result);
}

bool SystemController::setup(lumalink::http::server::WebServerConfig& httpConfig, openapi::OpenApiBuilder* openApi)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/system/",
            GetWithoutParams{[this](HttpRequestContext& context) -> HandlerResult { return getSystemStatus(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/system/", JsonWithoutParams{[this](HttpRequestContext& context, JsonDocument&& body) -> HandlerResult
                                              { return setSystemState(context, std::move(body)); }})
        .allowMethods("POST");
    if (openApi)
    {
        openApi->addRoute(
            "/api/system/",
            [](openapi::RouteBuilder& builder)
            {
                builder.get()
                    .operationId("getSystemStatus")
                    .summary("Get current system status")
                    .description("Retrieves the current runtime lifecycle and global light state.")
                    .jsonResponse<SystemStatusSpec>(lumalink::http::core::HttpStatus::Ok(), "Current system status.");

                builder.post()
                    .operationId("setSystemState")
                    .summary("Apply a system control request")
                    .description("Adjusts global brightness or requests shutdown or reboot.")
                    .jsonRequestBody<SystemRequestSpec>()
                    .jsonResponse<SystemControlMutationResultSpec>(lumalink::http::core::HttpStatus::Ok(),
                                                                   "System state updated.")
                    .jsonResponse<SystemControlMutationResultSpec>(lumalink::http::core::HttpStatus::Accepted(),
                                                                   "System request accepted.")
                    .jsonResponse<SystemControlMutationResultSpec>(lumalink::http::core::HttpStatus::Forbidden(),
                                                                   "System request rejected.")
                    .jsonResponse<SystemControlMutationResultSpec>(lumalink::http::core::HttpStatus::Conflict(),
                                                                   "System request conflicted.")
                    // this should be oneof<error,ProblemResponseSpec> but copilot removed that for some reason
                    .jsonResponse<lumalink::json::spec::error>(lumalink::http::core::HttpStatus::BadRequest(),
                                                               "System request body could not be parsed.")
                    .internalServerErrorResponse("An unexpected error occurred while processing the system request.");
            });
    }

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/system/hardware",
            GetWithoutParams{[this](HttpRequestContext& context) -> HandlerResult { return getHardware(context); }})
        .allowMethods("GET");
    if (openApi)
    {
        openApi->addRoute("/api/system/hardware",
                          [](openapi::RouteBuilder& builder)
                          {
                              builder.get()
                                  .operationId("getHardwareSnapshot")
                                  .summary("Get current hardware allocation state")
                                  .description("Returns hardware resource pools and their current allocations.")
                                  .jsonResponse<HardwareSnapshotSpec>(lumalink::http::core::HttpStatus::Ok(),
                                                                      "Current hardware allocation snapshot.");
                          });
    }

    return true;
}

} // namespace lumalink::module::http