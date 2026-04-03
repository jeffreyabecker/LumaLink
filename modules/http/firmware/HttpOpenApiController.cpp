#include "modules/http/firmware/HttpOpenApiController.h"

#include "modules/http/firmware/generated/HttpOpenApiDocument.h"

namespace PicoLED
{

namespace
{

using HttpRequestContext = httpadv::v1::core::HttpRequestContext;
using GetWithoutParams = HttpServerAdvanced::GetRequest::InvocationWithoutParams;

} // namespace

HttpServerAdvanced::HandlerResult HttpOpenApiController::getOpenApiDocument() const
{
    return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
        HttpServerAdvanced::HttpStatus::Ok(), std::string_view{"application/json"}, HttpOpenApiDocumentJson));
}

bool HttpOpenApiController::registerRoutes(HttpServerConfig& httpConfig)
{
    httpConfig
        .on<HttpServerAdvanced::GetRequest>(
            "/api/openapi.json", GetWithoutParams([this](HttpRequestContext&) { return getOpenApiDocument(); }))
        .allowMethods("GET");

    return true;
}

} // namespace PicoLED