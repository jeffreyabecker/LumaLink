#pragma once

#include <LumaLinkHttp.h>

#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include "modules/http/firmware/HttpRenderingServices.h"

namespace LumaLink
{

class HttpRenderingReadController
{
  public:
    explicit HttpRenderingReadController(const HttpRenderingReadService& service);

    [[nodiscard]] lumalink::http::handlers::HandlerResult getOutputCapabilities() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult listOutputs() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getOutput(std::string_view outputKey) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult listSegmentStates() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getSegmentsOverview() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getSegmentState(std::string_view segmentKey) const;

    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    const HttpRenderingReadService& service_;
};

} // namespace LumaLink