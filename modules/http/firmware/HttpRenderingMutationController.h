#pragma once

#include <LumaLinkHttp.h>

#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include "modules/http/firmware/HttpRenderingServices.h"

namespace lumalink
{

class HttpRenderingMutationController
{
  public:
    explicit HttpRenderingMutationController(const HttpRenderingMutationService& service);

    [[nodiscard]] lumalink::http::handlers::HandlerResult deleteOutput(std::string_view outputKey) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult upsertOutput(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult deleteSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult upsertSegmentDefinition(JsonDocument&& body) const;

    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(http::openapi::ModuleOpenApiBuilder* accessor) const;

  private:
    const HttpRenderingMutationService& service_;
};

} // namespace lumalink