#include "modules/http/firmware/HttpOpenApiController.h"
#include "modules/http/firmware/generated/HttpOpenApiDocument.h"

#include <ArduinoJson.h>

namespace PicoLED
{

namespace
{

using HttpRequestContext = httpadv::v1::core::HttpRequestContext;
using GetWithoutParams = HttpServerAdvanced::GetRequest::InvocationWithoutParams;

} // namespace

HttpServerAdvanced::HandlerResult HttpOpenApiController::getOpenApiDocument() const
{
    if (accessor_ != nullptr) {
        std::string composed = accessor_->getComposedOpenApiDocument();
        return HttpServerAdvanced::HandlerResult::responseResult(
            HttpServerAdvanced::StringResponse::create(HttpServerAdvanced::HttpStatus::Ok(),
                                                      std::string_view{"application/json"},
                                                      std::string_view{composed.data(), composed.size()}));
    }

    // Fallback to emitted document if accessor not provided.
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