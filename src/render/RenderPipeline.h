#pragma once

#include <cstdint>

#include "output/OutputManager.h"

namespace PicoLED
{

class IRenderFrameRenderer
{
  public:
    virtual ~IRenderFrameRenderer() = default;

    [[nodiscard]] virtual uint32_t frameIntervalMs() const = 0;
    virtual void renderFrame(OutputManager& outputManager, uint32_t frameNumber) = 0;
};

struct RenderPipelineTelemetry
{
    uint32_t renderedFramesTotal = 0;
    uint32_t lastFrameStartedAtMs = 0;
    uint32_t nextFrameDueAtMs = 0;
};

class RenderPipeline
{
  public:
    explicit RenderPipeline(OutputManager& outputManager);

    bool begin();
    [[nodiscard]] bool ready() const;
    void setRenderer(IRenderFrameRenderer* renderer);
    [[nodiscard]] bool loop(uint32_t nowMs);
    [[nodiscard]] RenderPipelineTelemetry telemetry() const;

  private:
    [[nodiscard]] bool renderDueFrame(uint32_t nowMs);

    OutputManager& outputManager_;
    IRenderFrameRenderer* renderer_ = nullptr;
    RenderPipelineTelemetry telemetry_{};
    bool initialized_ = false;
    bool started_ = false;
};

} // namespace PicoLED