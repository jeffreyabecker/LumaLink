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

    [[nodiscard]] HttpServerAdvanced::HandlerResult getOutputCapabilities() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult listOutputs() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getOutput(std::string_view outputKey) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult listSegmentStates() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getSegmentsOverview() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getSegmentState(std::string_view segmentKey) const;

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    const HttpRenderingReadService& service_;
};

} // namespace PicoLED