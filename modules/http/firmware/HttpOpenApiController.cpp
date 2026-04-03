#include "modules/http/firmware/HttpOpenApiController.h"
#include <string>

#include <ArduinoJson.h>

namespace PicoLED
{

namespace
{

using HttpRequestContext = httpadv::v1::core::HttpRequestContext;
using GetWithoutParams = HttpServerAdvanced::GetRequest::InvocationWithoutParams;
constexpr std::string_view EmptyOpenApiDocumentJson = R"json({
    "openapi": "3.1.0",
    "info": {
        "title": "PicoLED HTTP API",
        "version": "0.1.0"
    },
    "paths": {
        "/api/openapi.json": {
            "get": {
                "operationId": "getOpenApiDocument",
                "summary": "Get the emitted OpenAPI document."
            }
        },
        "/api/system/runtime": {
            "get": {
                "operationId": "getSystemRuntimeStatus",
                "summary": "Get runtime status."
            }
        }
    },
    "components": {}
})json";

} // namespace

HttpServerAdvanced::HandlerResult HttpOpenApiController::getOpenApiDocument() const
{
    if (accessor_ != nullptr)
    {
        std::string composed = accessor_->getComposedOpenApiDocument();
        return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
            HttpServerAdvanced::HttpStatus::Ok(), std::string_view{"application/json"},
            std::string_view{composed.data(), composed.size()}));
    }

    return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
        HttpServerAdvanced::HttpStatus::Ok(), std::string_view{"application/json"}, EmptyOpenApiDocumentJson));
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