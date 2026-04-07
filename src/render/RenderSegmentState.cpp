#include "render/RenderSegmentState.h"

#include <algorithm>

namespace LumaLink
{

RenderSegmentState::FrameRenderResult RenderSegmentState::renderDueFrame(const uint32_t tickIndex)
{
    static constexpr uint32_t ResourceRetryFrameCount = 1;

    if (!enabled || renderMode == SegmentRenderMode::Off)
    {
        nextEligibleFrameIndex = 0;
        lastRenderedTickIndex = tickIndex;
        if (!offPixelsCleared && pixels.size() != 0U)
        {
            std::fill(pixels.begin(), pixels.end(), lw::Color{});
            offPixelsCleared = true;
            return FrameRenderResult{.rendered = false, .outputShowNeeded = true};
        }

        return {};
    }

    offPixelsCleared = false;

    if (renderMode == SegmentRenderMode::External)
    {
        nextEligibleFrameIndex = 0;
        lastRenderedTickIndex = tickIndex;
        return {};
    }

    if (nextEligibleFrameIndex != 0U && tickIndex < nextEligibleFrameIndex)
    {
        return {};
    }

    if (!palette || effectStages.empty() || pixels.size() == 0U)
    {
        nextEligibleFrameIndex = tickIndex + ResourceRetryFrameCount;
        return {};
    }

    const uint32_t frameNumber = renderedFrames;
    const uint32_t tickDelta =
        renderedFrames == 0U || tickIndex <= lastRenderedTickIndex ? 0U : tickIndex - lastRenderedTickIndex;
    const Render::EffectRenderingContext timingContext{
        .renderSequence = frameNumber,
        .tickIndex = tickIndex,
        .tickDelta = tickDelta,
        .millisecondsPerTick = Render::RenderTickPeriodMs,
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
        nextEligibleFrameIndex = tickIndex + ResourceRetryFrameCount;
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
    lastRenderedTickIndex = tickIndex;
    const uint32_t tickDelay = std::max<uint32_t>(1U, nextScheduleHintTicks);
    nextEligibleFrameIndex = tickIndex + tickDelay;
    return FrameRenderResult{.rendered = true, .outputShowNeeded = true};
}

} // namespace LumaLink