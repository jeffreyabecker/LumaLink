#pragma once

#include "kernel/RenderingManager.h"
#include "platform/IHttpServer.h"
#include "render/OutputFactory.h"

namespace PicoLED
{

class HttpRenderingReadController
{
  public:
    HttpRenderingReadController(RenderingManager& renderingManager, OutputFactory& outputFactory);

    [[nodiscard]] HttpServerAdvanced::HandlerResult getOutputCapabilities() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult listOutputs() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getOutput(std::string_view outputKey) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult listSegmentStates() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getSegmentsOverview() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getSegmentState(std::string_view segmentKey) const;

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);

  private:
    RenderingManager& renderingManager_;
    OutputFactory& outputFactory_;
};

} // namespace PicoLED