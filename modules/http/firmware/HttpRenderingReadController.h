#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include "modules/http/firmware/HttpRenderingServices.h"
#include "platform/IHttpServer.h"

namespace PicoLED
{

class HttpRenderingReadController
{
  public:
    explicit HttpRenderingReadController(const HttpRenderingReadService& service);

    [[nodiscard]] lumalink::http::HandlerResult getOutputCapabilities() const;
    [[nodiscard]] lumalink::http::HandlerResult listOutputs() const;
    [[nodiscard]] lumalink::http::HandlerResult getOutput(std::string_view outputKey) const;
    [[nodiscard]] lumalink::http::HandlerResult getSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] lumalink::http::HandlerResult listSegmentStates() const;
    [[nodiscard]] lumalink::http::HandlerResult getSegmentsOverview() const;
    [[nodiscard]] lumalink::http::HandlerResult getSegmentState(std::string_view segmentKey) const;

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    const HttpRenderingReadService& service_;
};

} // namespace PicoLED