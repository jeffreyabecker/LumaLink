#include "render/RenderPipeline.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "render/DefaultEffect.h"

namespace PicoLED
{

RenderPipeline::RenderPipeline(OutputManager& outputManager, PaletteManager& paletteManager,
                               const IConfiguredRenderStateSource& configuredStateSource,
                               const IRenderEffectResolver* effectResolver)
    : outputManager_(outputManager), paletteManager_(paletteManager), configuredStateSource_(configuredStateSource),
      effectResolver_(effectResolver)
{
}

bool RenderPipeline::begin()
{
    initialized_ = outputManager_.ready() && paletteManager_.ready();

    if (initialized_)
    {
        (void)reconcileConfiguredState();
    }

    return initialized_;
}

bool RenderPipeline::ready() const
{
    return initialized_;
}

std::size_t RenderPipeline::rendererCount() const
{
    return appliedState_.segments.size();
}

RenderPipelineTelemetry RenderPipeline::telemetry() const
{
    return telemetry_;
}

const AppliedRenderStateSnapshot& RenderPipeline::appliedState() const
{
    return appliedState_;
}

RenderStateChange RenderPipeline::determineAppliedChangeMask(const ConfiguredRenderSegmentState& configuredSegment,
                                                             const AppliedRenderSegmentState& appliedSegment) const
{
    RenderStateChange changeMask = RenderStateChange::None;

    if (configuredSegment.enabled != appliedSegment.enabled)
    {
        changeMask |= RenderStateChange::Enabled;
    }

    if (configuredSegment.outputBindingKey != appliedSegment.outputBindingKey)
    {
        changeMask |= RenderStateChange::OutputBinding;
    }

    if (configuredSegment.paletteId != appliedSegment.paletteId)
    {
        changeMask |= RenderStateChange::PaletteSelection;
    }

    if (configuredSegment.effectId != appliedSegment.effectId)
    {
        changeMask |= RenderStateChange::EffectSelection;
    }

    if (configuredSegment.effectParameters != appliedSegment.effectParameters)
    {
        changeMask |= RenderStateChange::EffectParameters;
    }

    return changeMask;
}

Render::BaseEffectPtr RenderPipeline::createEffect(std::string_view effectId) const
{
    if (effectResolver_ != nullptr && !effectId.empty())
    {
        Render::BaseEffectPtr effect = effectResolver_->createEffect(effectId);
        if (effect != nullptr)
        {
            return effect;
        }
    }

    return std::make_unique<Render::DefaultEffect>();
}

void RenderPipeline::ensureEffect(AppliedRenderSegmentState& renderer, std::string_view effectId)
{
    if (renderer.effect == nullptr)
    {
        renderer.effect = createEffect(effectId);
    }
}

void RenderPipeline::refreshPalette(AppliedRenderSegmentState& renderer)
{
    if (!renderer.palette)
    {
        renderer.palette = paletteManager_.resolvePalette(renderer.paletteId);
        renderer.paletteVersion = paletteManager_.resolvedPaletteVersion();
    }
}

void RenderPipeline::applyEffectParameters(AppliedRenderSegmentState& renderer)
{
    if (renderer.effect == nullptr)
    {
        return;
    }

    std::vector<std::pair<std::string_view, Render::EffectParameterValue>> parameters;
    parameters.reserve(renderer.effectParameters.size());
    for (const RenderEffectParameterDto& parameter : renderer.effectParameters)
    {
        parameters.emplace_back(parameter.id, parameter.value);
    }

    renderer.effect->setParameters(parameters);
}

void RenderPipeline::populateConfiguredFields(AppliedRenderSegmentState& renderer,
                                              const ConfiguredRenderSegmentState& configuredSegment) const
{
    renderer.segmentKey = configuredSegment.segmentKey;
    renderer.enabled = configuredSegment.enabled;
    renderer.outputBindingKey = configuredSegment.outputBindingKey;
    renderer.paletteId = configuredSegment.paletteId;
    renderer.effectId = configuredSegment.effectId;
    renderer.effectParameters = configuredSegment.effectParameters;
}

bool RenderPipeline::reconcileConfiguredState()
{
    const ConfiguredRenderStateSnapshot configuredSnapshot = configuredStateSource_.snapshot();
    if (configuredSnapshot.stateVersion == appliedState_.configuredStateVersion)
    {
        return false;
    }

    std::vector<AppliedRenderSegmentState> previousSegments = std::move(appliedState_.segments);
    std::vector<AppliedRenderSegmentState> nextSegments;
    nextSegments.reserve(configuredSnapshot.segments.size());

    RenderStateChange aggregateChangeMask = RenderStateChange::None;

    for (const ConfiguredRenderSegmentState& configuredSegment : configuredSnapshot.segments)
    {
        AppliedRenderSegmentState nextSegment{};
        RenderStateChange changeMask = RenderStateChange::SegmentAdded;

        const auto existingIterator =
            std::find_if(previousSegments.begin(), previousSegments.end(),
                         [&configuredSegment](const AppliedRenderSegmentState& appliedSegment)
                         { return appliedSegment.segmentKey == configuredSegment.segmentKey; });

        if (existingIterator != previousSegments.end())
        {
            nextSegment = std::move(*existingIterator);
            previousSegments.erase(existingIterator);
            changeMask = determineAppliedChangeMask(configuredSegment, nextSegment);
        }

        populateConfiguredFields(nextSegment, configuredSegment);

        if (changeMask == RenderStateChange::SegmentAdded ||
            hasAnyRenderStateChange(changeMask, RenderStateChange::EffectSelection))
        {
            nextSegment.effect = createEffect(nextSegment.effectId);
            ensureEffect(nextSegment, nextSegment.effectId);
            applyEffectParameters(nextSegment);
            nextSegment.effect->resetRuntimeState();
            nextSegment.renderedFrames = 0;
            nextSegment.nextFrameDueAtMs = 0;
        }
        else if (hasAnyRenderStateChange(changeMask, RenderStateChange::EffectParameters))
        {
            applyEffectParameters(nextSegment);
        }

        if (changeMask == RenderStateChange::SegmentAdded ||
            hasAnyRenderStateChange(changeMask, RenderStateChange::PaletteSelection))
        {
            nextSegment.palette.reset();
            nextSegment.paletteVersion = 0;
        }

        if (changeMask == RenderStateChange::SegmentAdded ||
            hasAnyRenderStateChange(changeMask, RenderStateChange::OutputBinding | RenderStateChange::OutputTopology |
                                                    RenderStateChange::SegmentTopology))
        {
            nextSegment.renderedFrames = 0;
            nextSegment.nextFrameDueAtMs = 0;

            if (nextSegment.effect != nullptr)
            {
                nextSegment.effect->resetRuntimeState();
            }
        }

        ensureEffect(nextSegment, nextSegment.effectId);
        refreshPalette(nextSegment);

        nextSegment.lastAppliedChangeMask = changeMask;
        nextSegment.lastAppliedChangeClass = classifyRenderStateChange(changeMask);
        nextSegment.appliedStateVersion = configuredSnapshot.stateVersion;
        aggregateChangeMask |= changeMask;
        nextSegments.push_back(std::move(nextSegment));
    }

    if (!previousSegments.empty())
    {
        aggregateChangeMask |= RenderStateChange::SegmentRemoved;
    }

    if (aggregateChangeMask == RenderStateChange::None)
    {
        aggregateChangeMask = configuredSnapshot.lastCommittedChangeMask;
    }

    appliedState_.segments = std::move(nextSegments);
    appliedState_.configuredStateVersion = configuredSnapshot.stateVersion;
    appliedState_.appliedStateVersion = configuredSnapshot.stateVersion;
    appliedState_.outputGeneration = configuredSnapshot.outputGeneration;
    appliedState_.mappingGeneration = configuredSnapshot.mappingGeneration;
    appliedState_.lastAppliedChangeMask = aggregateChangeMask;
    appliedState_.lastAppliedChangeClass = classifyRenderStateChange(aggregateChangeMask);

    telemetry_.renderAppliedStateVersion = appliedState_.appliedStateVersion;
    telemetry_.lastAppliedChangeMask = appliedState_.lastAppliedChangeMask;
    telemetry_.lastAppliedChangeClass = appliedState_.lastAppliedChangeClass;
    return true;
}

void RenderPipeline::scheduleNextFrame(AppliedRenderSegmentState& renderer, const uint32_t nowMs,
                                       const uint32_t nextFrameDueInMs)
{
    if (renderer.nextFrameDueAtMs == 0)
    {
        renderer.nextFrameDueAtMs = nowMs + nextFrameDueInMs;
    }
    else
    {
        renderer.nextFrameDueAtMs += nextFrameDueInMs;
    }
}

bool RenderPipeline::loop(uint32_t nowMs)
{
    if (!initialized_)
    {
        return false;
    }

    (void)reconcileConfiguredState();

    if (appliedState_.segments.empty())
    {
        telemetry_.nextFrameDueAtMs = 0;
        return false;
    }

    return renderDueFrame(nowMs);
}

bool RenderPipeline::renderDueFrame(uint32_t nowMs)
{
    static constexpr uint32_t ResourceRetryDelayMs = 1;

    bool renderedAny = false;
    uint32_t nextFrameDueAtMs = 0;

    for (AppliedRenderSegmentState& renderer : appliedState_.segments)
    {
        if (!renderer.enabled)
        {
            renderer.nextFrameDueAtMs = 0;
            continue;
        }

        if (renderer.nextFrameDueAtMs != 0 && nowMs < renderer.nextFrameDueAtMs)
        {
            nextFrameDueAtMs = nextFrameDueAtMs == 0 ? renderer.nextFrameDueAtMs
                                                     : std::min(nextFrameDueAtMs, renderer.nextFrameDueAtMs);
            continue;
        }

        if (!renderer.palette)
        {
            refreshPalette(renderer);
        }

        auto pixels = outputManager_.pixelsForSegment(renderer.outputBindingKey);
        if (!pixels.has_value() || !renderer.palette)
        {
            scheduleNextFrame(renderer, nowMs, ResourceRetryDelayMs);
            nextFrameDueAtMs = nextFrameDueAtMs == 0 ? renderer.nextFrameDueAtMs
                                                     : std::min(nextFrameDueAtMs, renderer.nextFrameDueAtMs);
            continue;
        }

        const uint32_t nextFrameDueInMs = renderer.effect->render(*pixels, *renderer.palette, renderer.renderedFrames);
        ++renderer.renderedFrames;
        scheduleNextFrame(renderer, nowMs, nextFrameDueInMs);
        nextFrameDueAtMs =
            nextFrameDueAtMs == 0 ? renderer.nextFrameDueAtMs : std::min(nextFrameDueAtMs, renderer.nextFrameDueAtMs);
        renderedAny = true;
    }

    telemetry_.nextFrameDueAtMs = nextFrameDueAtMs;

    if (!renderedAny)
    {
        return false;
    }

    outputManager_.show();

    telemetry_.lastFrameStartedAtMs = nowMs;
    ++telemetry_.renderedFramesTotal;

    return true;
}

} // namespace PicoLED