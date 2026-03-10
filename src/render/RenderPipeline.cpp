#include "render/RenderPipeline.h"

#include <algorithm>

namespace PicoLED
{

RenderPipeline::RenderPipeline(OutputManager& outputManager, PaletteManager& paletteManager)
    : outputManager_(outputManager), paletteManager_(paletteManager)
{
}

bool RenderPipeline::begin()
{
    initialized_ = outputManager_.ready() && paletteManager_.ready();
    return initialized_;
}

bool RenderPipeline::ready() const
{
    return initialized_;
}

void RenderPipeline::setRenderer(IRenderFrameRenderer* renderer)
{
    renderer_ = renderer;
}

bool RenderPipeline::loop(uint32_t nowMs)
{
    if (!initialized_ || renderer_ == nullptr)
    {
        return false;
    }

    if (!started_)
    {
        started_ = true;
        return renderDueFrame(nowMs);
    }

    if (nowMs < telemetry_.nextFrameDueAtMs)
    {
        return false;
    }

    return renderDueFrame(nowMs);
}

RenderPipelineTelemetry RenderPipeline::telemetry() const
{
    return telemetry_;
}

bool RenderPipeline::renderDueFrame(uint32_t nowMs)
{
    const uint32_t frameIntervalMs = std::max(renderer_->frameIntervalMs(), uint32_t{1});
    (void)paletteManager_.refreshGeneratedPalettes();
    renderer_->renderFrame(outputManager_, paletteManager_, telemetry_.renderedFramesTotal);
    outputManager_.show();

    telemetry_.lastFrameStartedAtMs = nowMs;
    telemetry_.renderAppliedStateVersion = static_cast<uint32_t>(paletteManager_.resolvedPaletteVersion());
    ++telemetry_.renderedFramesTotal;

    if (telemetry_.nextFrameDueAtMs == 0)
    {
        telemetry_.nextFrameDueAtMs = nowMs + frameIntervalMs;
    }
    else
    {
        telemetry_.nextFrameDueAtMs += frameIntervalMs;
    }

    return true;
}

} // namespace PicoLED