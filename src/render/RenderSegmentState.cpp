#include "render/RenderSegmentState.h"

#include <algorithm>

namespace PicoLED
{

RenderSegmentState::FrameRenderResult RenderSegmentState::renderDueFrame(const uint32_t cadenceIndex,
                                                                         const uint32_t cadenceQuantumMs)
{
    static constexpr uint32_t ResourceRetryFrameCount = 1;

    if (renderMode == SegmentRenderMode::Off)
    {
        nextEligibleFrameIndex = 0;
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
        nextEligibleFrameIndex = 0;
        return {};
    }

    if (nextEligibleFrameIndex != 0U && cadenceIndex < nextEligibleFrameIndex)
    {
        return {};
    }

    if (!palette || effectStages.empty() || pixels.size() == 0U)
    {
        nextEligibleFrameIndex = cadenceIndex + ResourceRetryFrameCount;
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
        nextEligibleFrameIndex = cadenceIndex + ResourceRetryFrameCount;
        return {};
    }

    ++renderedFrames;
    const uint32_t quantum = (cadenceQuantumMs > 0U) ? cadenceQuantumMs : 1U;
    const uint32_t delayCadence = std::max(1U, nextFrameDelayMs / quantum);
    nextEligibleFrameIndex = cadenceIndex + delayCadence;
    return FrameRenderResult{.rendered = true, .outputShowNeeded = true};
}

} // namespace PicoLED