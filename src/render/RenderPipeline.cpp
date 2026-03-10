#include "render/RenderPipeline.h"

#include <algorithm>

namespace PicoLED
{

RenderPipeline::RenderPipeline(OutputManager& outputManager) : outputManager_(outputManager)
{
}

bool RenderPipeline::begin()
{
    initialized_ = outputManager_.ready();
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
    renderer_->renderFrame(outputManager_, telemetry_.renderedFramesTotal);
    outputManager_.show();

    telemetry_.lastFrameStartedAtMs = nowMs;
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