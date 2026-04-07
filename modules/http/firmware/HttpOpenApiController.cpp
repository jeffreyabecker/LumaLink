#include "modules/http/firmware/HttpOpenApiController.h"
#include <string>

#include <ArduinoJson.h>

namespace PicoLED
{

namespace
{

using HttpRequestContext = lumalink::http::core::HttpRequestContext;
using GetWithoutParams = lumalink::http::GetRequest::InvocationWithoutParams;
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

lumalink::http::HandlerResult HttpOpenApiController::getOpenApiDocument() const
{
    if (accessor_ != nullptr)
    {
        std::string composed = accessor_->getComposedOpenApiDocument();
        return lumalink::http::HandlerResult::responseResult(lumalink::http::StringResponse::create(
            lumalink::http::HttpStatus::Ok(), std::string_view{"application/json"},
            std::string_view{composed.data(), composed.size()}));
    }

    return lumalink::http::HandlerResult::responseResult(lumalink::http::StringResponse::create(
        lumalink::http::HttpStatus::Ok(), std::string_view{"application/json"}, EmptyOpenApiDocumentJson));
}

bool HttpOpenApiController::registerRoutes(HttpServerConfig& httpConfig)
{
    httpConfig
        .on<lumalink::http::GetRequest>(
            "/api/openapi.json", GetWithoutParams([this](HttpRequestContext&) { return getOpenApiDocument(); }))
        .allowMethods("GET");

    return true;
}

} // namespace PicoLED