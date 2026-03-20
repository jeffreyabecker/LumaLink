#include "render/RenderSegmentState.h"

#include <algorithm>

namespace PicoLED
{

RenderSegmentState::FrameRenderResult RenderSegmentState::renderDueFrame(const uint32_t cadenceIndex)
{
    static constexpr uint32_t ResourceRetryFrameCount = 1;

    if (renderMode == SegmentRenderMode::Off)
    {
        nextEligibleFrameIndex = 0;
        lastRenderedCadenceIndex = cadenceIndex;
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
        lastRenderedCadenceIndex = cadenceIndex;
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
    const uint32_t tickDelta =
        renderedFrames == 0U || cadenceIndex <= lastRenderedCadenceIndex ? 0U : cadenceIndex - lastRenderedCadenceIndex;
    const Render::EffectRenderingContext timingContext{
        .renderSequence = frameNumber,
        .tickIndex = cadenceIndex,
        .tickDelta = tickDelta,
        .millisecondsPerTick = 33U,
    };

    uint32_t nextScheduleHintTicks = UINT32_MAX;
    bool renderedStage = false;
    for (auto& effectStage : effectStages)
    {
        if (effectStage == nullptr)
        {
            continue;
        }

        effectStage->render(pixels, *palette, timingContext);
        renderedStage = true;
    }

    if (!renderedStage)
    {
        nextEligibleFrameIndex = cadenceIndex + ResourceRetryFrameCount;
        return {};
    }

    for (auto& effectStage : effectStages)
    {
        if (effectStage == nullptr)
        {
            continue;
        }

        nextScheduleHintTicks = std::min(nextScheduleHintTicks, effectStage->computeScheduleHint(timingContext));
    }

    ++renderedFrames;
    lastRenderedCadenceIndex = cadenceIndex;
    const uint32_t tickDelay = std::max(1U, nextScheduleHintTicks);
    nextEligibleFrameIndex = cadenceIndex + tickDelay;
    return FrameRenderResult{.rendered = true, .outputShowNeeded = true};
}

} // namespace PicoLED