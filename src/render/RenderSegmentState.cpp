#include "render/RenderSegmentState.h"

#include <algorithm>

namespace PicoLED
{

RenderSegmentState::FrameRenderResult RenderSegmentState::renderDueFrame(const uint32_t currentFrameIndex)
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

    if (nextEligibleFrameIndex != 0U && currentFrameIndex < nextEligibleFrameIndex)
    {
        return {};
    }

    if (!palette || effectStages.empty() || pixels.size() == 0U)
    {
        nextEligibleFrameIndex = currentFrameIndex + ResourceRetryFrameCount;
        return {};
    }

    const uint32_t frameNumber = renderedFrames;
    uint32_t nextFrameDelayFrames = UINT32_MAX;
    bool renderedStage = false;
    for (auto& effectStage : effectStages)
    {
        if (effectStage == nullptr)
        {
            continue;
        }

        nextFrameDelayFrames = std::min(nextFrameDelayFrames, effectStage->render(pixels, *palette, frameNumber));
        renderedStage = true;
    }

    if (!renderedStage)
    {
        nextEligibleFrameIndex = currentFrameIndex + ResourceRetryFrameCount;
        return {};
    }

    ++renderedFrames;
    nextEligibleFrameIndex = currentFrameIndex + std::max<uint32_t>(1U, nextFrameDelayFrames);
    return FrameRenderResult{.rendered = true, .outputShowNeeded = true};
}

} // namespace PicoLED