#include "modules/http/firmware/HttpOpenApiController.h"
#include <string>

#include <ArduinoJson.h>

namespace lumalink
{

namespace
{

using HttpRequestContext = lumalink::http::core::HttpRequestContext;
using GetWithoutParams = lumalink::http::handlers::GetRequest::InvocationWithoutParams;
constexpr std::string_view EmptyOpenApiDocumentJson = R"json({
    "openapi": "3.1.0",
    "info": {
        "title": "LumaLink HTTP API",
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

lumalink::http::handlers::HandlerResult HttpOpenApiController::getOpenApiDocument() const
{
    if (accessor_ != nullptr)
    {
        std::string composed = accessor_->getComposedOpenApiDocument();
        return lumalink::http::handlers::HandlerResult::responseResult(lumalink::http::response::StringResponse::create(
            lumalink::http::core::HttpStatus::Ok(), std::string_view{"application/json"},
            std::string_view{composed.data(), composed.size()}));
    }

    return lumalink::http::handlers::HandlerResult::responseResult(lumalink::http::response::StringResponse::create(
        lumalink::http::core::HttpStatus::Ok(), std::string_view{"application/json"}, EmptyOpenApiDocumentJson));
}

bool HttpOpenApiController::registerRoutes(lumalink::http::server::WebServerConfig& httpConfig)
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/openapi.json", GetWithoutParams{[this](HttpRequestContext&) -> lumalink::http::handlers::HandlerResult
                                                  { return this->getOpenApiDocument(); }})
        .allowMethods("GET");

    return true;
}

} // namespace lumalink