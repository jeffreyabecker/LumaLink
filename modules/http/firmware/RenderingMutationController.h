#pragma once

#include <LumaLinkHttp.h>

#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/OpenApiAccessor.h"
#include "modules/http/firmware/RenderingServices.h"

namespace lumalink::module::http
{

class RenderingMutationController
{
  public:
    explicit RenderingMutationController(const RenderingMutationService& service);

    [[nodiscard]] HandlerResult deleteOutput(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult upsertOutput(HttpRequestContext& context, JsonDocument&& body) const;
    [[nodiscard]] HandlerResult deleteSegmentDefinition(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult upsertSegmentDefinition(HttpRequestContext& context, JsonDocument&& body) const;

    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(openapi::OpenApiBuilder* accessor) const;

  private:
    const RenderingMutationService& service_;
};

} // namespace lumalink::module::http