#include "modules/http/firmware/HttpSystemController.h"

namespace lumalink
{

namespace
{

using HttpRequestContext = lumalink::http::core::HttpRequestContext;
using GetWithoutParams = lumalink::http::handlers::GetRequest::InvocationWithoutParams;
using JsonWithoutParams = lumalink::http::handlers::Json::InvocationWithoutParams;

} // namespace

bool HttpSystemController::setup(lumalink::http::server::WebServerConfig& httpConfig,
                                 http::openapi::ModuleOpenApiBuilder* openApi)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/system/", GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                                             { return this->getSystemStatus(); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/system/", JsonWithoutParams{[this](HttpRequestContext&,
                                                     JsonDocument&& body) -> lumalink::http::handlers::HandlerResult
                                              { return this->setSystemState(std::move(body)); }})
        .allowMethods("POST");
    if (openApi)
    {
        openApi->addRoute(
            "/api/system/",
            [](http::openapi::ModuleRouteBuilder& builder)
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
            GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                             { return this->getHardware(); }})
        .allowMethods("GET");
    if (openApi)
    {
        openApi->addRoute("/api/system/hardware",
                          [](http::openapi::ModuleRouteBuilder& builder)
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

} // namespace lumalink