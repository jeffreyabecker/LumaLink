#include "render/RenderSegmentState.h"

#include <algorithm>

namespace PicoLED
{

RenderSegmentState::FrameRenderResult RenderSegmentState::renderDueFrame(const uint32_t nowMs)
{
    static constexpr uint32_t ResourceRetryDelayMs = 1;

    if (renderMode == SegmentRenderMode::Off)
    {
        nextFrameDueAtMs = 0;
        if (!offPixelsCleared && pixels.size() != 0U)
        {
            std::fill(pixels.begin(), pixels.end(), Color{});
            offPixelsCleared = true;
            return FrameRenderResult{.rendered = false, .outputShowNeeded = true};
        }

        return {};
    }

    offPixelsCleared = false;

    if (renderMode == SegmentRenderMode::External)
    {
        nextFrameDueAtMs = 0;
        return {};
    }

    if (nextFrameDueAtMs != 0U && nowMs < nextFrameDueAtMs)
    {
        return {};
    }

    if (!palette || effectStages.empty() || pixels.size() == 0U)
    {
        nextFrameDueAtMs = nowMs + ResourceRetryDelayMs;
        return {};
    }

    const uint32_t frameNumber = renderedFrames;
    uint32_t nextFrameDelayMs = UINT32_MAX;
    bool renderedStage = false;
    for (auto& effectStage : effectStages)
    {
        if (effectStage == nullptr)
        {
            continue;
        }

        nextFrameDelayMs = std::min(nextFrameDelayMs, effectStage->render(pixels, *palette, frameNumber));
        renderedStage = true;
    }

    if (!renderedStage)
    {
        nextFrameDueAtMs = nowMs + ResourceRetryDelayMs;
        return {};
    }

    ++renderedFrames;
    nextFrameDueAtMs = nowMs + std::max<uint32_t>(1U, nextFrameDelayMs);
    return FrameRenderResult{.rendered = true, .outputShowNeeded = true};
}

} // namespace PicoLED