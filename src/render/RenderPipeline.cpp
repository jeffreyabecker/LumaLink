#include "render/RenderPipeline.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "config/OutputsConfig.h"
#include "config/SegmentConfig.h"
#include "render/DefaultEffect.h"

namespace PicoLED
{

namespace
{

static constexpr std::string_view FallbackPaletteId = "fallback";

} // namespace

RenderPipeline::RenderPipeline(RenderingManager& renderingManager, PaletteManager& paletteManager,
                               const EffectManager* effectManager)
    : renderingManager_(renderingManager), paletteManager_(paletteManager), effectManager_(effectManager)
{
}

bool RenderPipeline::reconfigureFromOutputsConfig()
{
    const OutputsConfig& outputsConfig = renderingManager_.outputsConfig();
    OutputBuildResult candidate = OutputFactory::build(outputsConfig);
    if (!candidate.ok())
    {
        return false;
    }

    return adoptOutputsBuildResult(std::move(candidate));
}

bool RenderPipeline::adoptOutputsBuildResult(OutputBuildResult buildResult)
{
    if (!buildResult.ok())
    {
        return false;
    }

    buildResult_ = std::move(buildResult);
    consecutiveBusySkips_.assign(buildResult_.outputs.size(), 0U);
    rebuildResolver();
    refreshRuntimeTotals();
    return true;
}

void RenderPipeline::rebuildResolver()
{
    const SegmentConfig& segmentConfig = renderingManager_.segmentConfig();
    resolver_ = std::make_unique<OutputRangeResolver>(buildResult_, segmentConfig);
}

void RenderPipeline::refreshRuntimeTotals()
{
    telemetry_.outputsTotal = static_cast<uint32_t>(buildResult_.outputs.size());
    telemetry_.outputsAddressableTotal = 0;

    for (const BuiltOutput& output : buildResult_.outputs)
    {
        if (output.isAddressable())
        {
            ++telemetry_.outputsAddressableTotal;
        }
    }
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
    const uint64_t configuredFingerprint = fingerprintConfiguredRenderSegment(configuredSegment);
    if (configuredFingerprint == appliedSegment.appliedConfigFingerprint)
    {
        return RenderStateChange::None;
    }

    RenderStateChange changeMask = RenderStateChange::None;

    if (configuredSegment.enabled != appliedSegment.enabled)
    {
        changeMask |= RenderStateChange::Enabled;
    }

    if (configuredSegment.paletteId != appliedSegment.selectedPaletteId)
    {
        changeMask |= RenderStateChange::PaletteSelection;
    }

    if (fingerprintRenderEffectSelection(configuredSegment.effectId) !=
        appliedSegment.appliedEffectSelectionFingerprint)
    {
        changeMask |= RenderStateChange::EffectSelection;
    }

    if (fingerprintRenderEffectParameters(configuredSegment.effectParameters) !=
        appliedSegment.appliedEffectParametersFingerprint)
    {
        changeMask |= RenderStateChange::EffectParameters;
    }

    return changeMask;
}

Render::BaseEffectPtr RenderPipeline::createEffect(std::string_view effectId) const
{
    if (effectManager_ != nullptr && !effectId.empty())
    {
        const Render::EffectRegistration* registration = effectManager_->find(effectId);
        if (registration != nullptr)
        {
            Render::BaseEffectPtr effect = registration->createInstance();
            if (effect != nullptr)
            {
                return effect;
            }
        }
    }

    return std::make_unique<Render::DefaultEffect>();
}

RuntimePaletteHandle RenderPipeline::resolvePalette(std::string_view paletteId) const
{
    const std::span<const PaletteDefinitionConfig> palettes = paletteManager_.palettes();
    if (palettes.empty())
    {
        return nullptr;
    }

    const PaletteDefinitionConfig* fallback = &palettes.front();
    const PaletteDefinitionConfig* selected = nullptr;

    for (const PaletteDefinitionConfig& palette : palettes)
    {
        if (palette.id == FallbackPaletteId)
        {
            fallback = &palette;
        }

        if (palette.id == paletteId)
        {
            selected = &palette;
        }
    }

    return buildRuntimePaletteFromDefinition(selected == nullptr ? *fallback : *selected);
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
    const uint64_t paletteCatalogVersion = paletteManager_.catalogVersion();
    if (!renderer.palette || renderer.paletteVersion != paletteCatalogVersion)
    {
        renderer.palette = resolvePalette(renderer.selectedPaletteId);
        renderer.paletteVersion = paletteCatalogVersion;
    }
}

void RenderPipeline::applyEffectParameters(AppliedRenderSegmentState& renderer,
                                           const std::span<const RenderEffectParameterDto> effectParameters)
{
    if (renderer.effect == nullptr)
    {
        return;
    }

    std::vector<std::pair<std::string_view, Render::EffectParameterValue>> parameters;
    parameters.reserve(effectParameters.size());
    for (const RenderEffectParameterDto& parameter : effectParameters)
    {
        parameters.emplace_back(parameter.id, parameter.value);
    }

    renderer.effect->setParameters(parameters);
}

void RenderPipeline::updateAppliedConfigSummary(AppliedRenderSegmentState& renderer,
                                                const ConfiguredRenderSegmentState& configuredSegment) const
{
    renderer.segmentKey = configuredSegment.segmentKey;
    renderer.enabled = configuredSegment.enabled;
    renderer.selectedPaletteId = configuredSegment.paletteId;
    renderer.appliedConfigFingerprint = fingerprintConfiguredRenderSegment(configuredSegment);
    renderer.appliedEffectSelectionFingerprint = fingerprintRenderEffectSelection(configuredSegment.effectId);
    renderer.appliedEffectParametersFingerprint = fingerprintRenderEffectParameters(configuredSegment.effectParameters);
}

bool RenderPipeline::reconcileConfiguredState()
{
    const ConfiguredRenderStateSnapshot configuredSnapshot = renderingManager_.snapshot();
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

        updateAppliedConfigSummary(nextSegment, configuredSegment);

        if (changeMask == RenderStateChange::SegmentAdded ||
            hasAnyRenderStateChange(changeMask, RenderStateChange::EffectSelection))
        {
            nextSegment.effect = createEffect(configuredSegment.effectId);
            ensureEffect(nextSegment, configuredSegment.effectId);
            applyEffectParameters(nextSegment, configuredSegment.effectParameters);
            nextSegment.effect->resetRuntimeState();
            nextSegment.renderedFrames = 0;
            nextSegment.nextFrameDueAtMs = 0;
        }
        else if (hasAnyRenderStateChange(changeMask, RenderStateChange::EffectParameters))
        {
            applyEffectParameters(nextSegment, configuredSegment.effectParameters);
        }

        if (changeMask == RenderStateChange::SegmentAdded ||
            hasAnyRenderStateChange(changeMask, RenderStateChange::PaletteSelection))
        {
            nextSegment.palette.reset();
            nextSegment.paletteVersion = 0;
        }

        if (changeMask == RenderStateChange::SegmentAdded ||
            hasAnyRenderStateChange(changeMask, RenderStateChange::OutputTopology | RenderStateChange::SegmentTopology))
        {
            nextSegment.renderedFrames = 0;
            nextSegment.nextFrameDueAtMs = 0;

            if (nextSegment.effect != nullptr)
            {
                nextSegment.effect->resetRuntimeState();
            }
        }

        ensureEffect(nextSegment, configuredSegment.effectId);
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
    const ConfiguredRenderStateSnapshot configuredSnapshot = renderingManager_.snapshot();

    if (configuredSnapshot.outputGeneration != outputGeneration_)
    {
        if (!reconfigureFromOutputsConfig())
        {
            return false;
        }

        outputGeneration_ = configuredSnapshot.outputGeneration;
        mappingGeneration_ = configuredSnapshot.mappingGeneration;
    }
    else if (configuredSnapshot.mappingGeneration != mappingGeneration_)
    {
        rebuildResolver();
        mappingGeneration_ = configuredSnapshot.mappingGeneration;
    }

    if (!initialized_)
    {
        initialized_ = renderingManager_.ready() && paletteManager_.ready() &&
                       (resolver_ != nullptr || reconfigureFromOutputsConfig());
        if (!initialized_)
        {
            return false;
        }

        (void)reconcileConfiguredState();
    }

    (void)reconcileConfiguredState();

    if (appliedState_.segments.empty())
    {
        telemetry_.nextFrameDueAtMs = 0;
        return false;
    }

    return renderDueFrame(nowMs);
}

std::optional<PixelView> RenderPipeline::pixelsForSegment(std::string_view key)
{
    if (!resolver_)
    {
        ++telemetry_.mappingMissTotal;
        return std::nullopt;
    }

    std::optional<PixelView> pixels = resolver_->pixelsForSegment(key);
    if (!pixels.has_value())
    {
        ++telemetry_.mappingMissTotal;
    }

    return pixels;
}

const OutputBuildResult& RenderPipeline::outputs() const
{
    return buildResult_;
}

bool RenderPipeline::showOutputs()
{
    for (std::size_t index = 0; index < buildResult_.outputs.size(); ++index)
    {
        BuiltOutput& output = buildResult_.outputs[index];
        if (!output.descriptor.enabled || !output.isAddressable())
        {
            consecutiveBusySkips_[index] = 0;
            continue;
        }

        if (!output.isReadyToUpdate())
        {
            ++telemetry_.showSkippedBusyTotal;
            ++consecutiveBusySkips_[index];
            if (consecutiveBusySkips_[index] == (RenderingBusySkipBudget + 1U))
            {
                ++telemetry_.busyWarningTotal;
            }
            continue;
        }

        output.show();
        ++telemetry_.showCallsTotal;
        consecutiveBusySkips_[index] = 0;
    }

    return true;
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

        refreshPalette(renderer);

        auto pixels = pixelsForSegment(renderer.segmentKey);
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

    showOutputs();

    telemetry_.lastFrameStartedAtMs = nowMs;
    ++telemetry_.renderedFramesTotal;

    return true;
}

} // namespace PicoLED