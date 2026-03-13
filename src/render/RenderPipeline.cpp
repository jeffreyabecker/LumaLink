#include "render/RenderPipeline.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "config/OutputsConfig.h"
#include "config/SegmentConfig.h"
#include "modules/effects_core/EffectsCoreModule.h"
#include "render/FillEffect.h"

namespace PicoLED
{

namespace
{

static constexpr std::string_view FallbackPaletteId = "fallback";
static constexpr std::string_view FallbackEffectId = EffectsCoreModule::DefaultEffectId;
static constexpr std::string_view FallbackEffectSourceModule = EffectsCoreModule::ModuleName;
static constexpr std::string_view EmergencyFallbackEffectId = "render.default";
static constexpr std::string_view EmergencyFallbackEffectSourceModule = "render.pipeline";
static constexpr std::string_view EmergencyFallbackPaletteStops = "0,000000|255,FFFFFF";

[[nodiscard]] std::string_view outputConfigKey(const OutputConfig& outputConfig)
{
    return std::visit([](const auto& concreteConfig) -> std::string_view { return concreteConfig.key; },
                      outputConfig.value);
}

} // namespace

struct RenderPipeline::ResolvedEffectAssignment
{
    AppliedRenderEffectAssignmentState state{};
};

RenderPipeline::RenderPipeline(RenderingManager& renderingManager, PaletteManager& paletteManager,
                               IRenderCommandQueue& renderCommandQueue, const EffectManager* effectManager)
    : renderingManager_(renderingManager), paletteManager_(paletteManager), renderCommandQueue_(renderCommandQueue),
      effectManager_(effectManager)
{
}

bool RenderPipeline::reconfigureFromOutputsConfig(const OutputsConfig& outputsConfig)
{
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
    adoptOutputOwnership(buildResult_);
    consecutiveBusySkips_.assign(outputDescriptors_.size(), 0U);
    rebuildResolver();
    refreshAllRuntimeSegmentPixels();
    refreshRuntimeTotals();
    return true;
}

void RenderPipeline::rebuildResolver()
{
    resolver_ = std::make_unique<OutputRangeResolver>(
        std::span<const OutputDescriptor>{outputDescriptors_.data(), outputDescriptors_.size()},
        [this](std::string_view key) { return findOutputBus(key); }, segmentConfig_);
}

void RenderPipeline::refreshRuntimeTotals()
{
    telemetry_.outputsTotal = static_cast<uint32_t>(outputDescriptors_.size());
    telemetry_.outputsAddressableTotal = 0;

    for (const OutputDescriptor& output : outputDescriptors_)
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

const std::map<std::string, RenderSegmentState>& RenderPipeline::runtimeSegments() const
{
    return runtimeSegments_;
}

AppliedRenderStateSnapshot RenderPipeline::appliedState() const
{
    return buildAppliedStateSnapshot();
}

AppliedRenderEffectAssignmentState
RenderPipeline::buildAppliedEffectAssignment(const RenderSegmentState& runtimeSegment)
{
    AppliedRenderEffectAssignmentState state;
    state.configured = runtimeSegment.configuredEffectAssignment;
    state.resolvedEffectId = runtimeSegment.resolvedEffectId;
    state.resolvedSourceModule = runtimeSegment.resolvedSourceModule;
    state.fallbackReason = runtimeSegment.fallbackReason;
    state.resolvedCatalogVersion = runtimeSegment.resolvedCatalogVersion;
    state.requestedEffectAvailable = runtimeSegment.requestedEffectAvailable;
    state.usingFallback = runtimeSegment.usingFallback;
    return state;
}

AppliedRenderStateSnapshot RenderPipeline::buildAppliedStateSnapshot() const
{
    AppliedRenderStateSnapshot snapshot;
    snapshot.configuredStateVersion = renderingManager_.snapshot().stateVersion;
    snapshot.appliedStateVersion = runtimeStateVersion_;
    snapshot.outputGeneration = outputGeneration_;
    snapshot.mappingGeneration = mappingGeneration_;
    snapshot.renderedFramesTotal = telemetry_.renderedFramesTotal;
    snapshot.lastAppliedChangeMask = lastAppliedChangeMask_;
    snapshot.lastAppliedChangeClass = lastAppliedChangeClass_;
    snapshot.segments.reserve(runtimeSegments_.size());

    for (const auto& [segmentKey, runtimeSegment] : runtimeSegments_)
    {
        (void)segmentKey;

        AppliedRenderSegmentState appliedSegment;
        appliedSegment.segmentKey = runtimeSegment.segmentKey;
        appliedSegment.renderMode = runtimeSegment.renderMode;
        appliedSegment.selectedPaletteSource = runtimeSegment.selectedPaletteSource;
        appliedSegment.effectAssignment = buildAppliedEffectAssignment(runtimeSegment);
        appliedSegment.renderedFrames = runtimeSegment.renderedFrames;
        appliedSegment.nextFrameDueAtMs = runtimeSegment.nextFrameDueAtMs;
        appliedSegment.lastAppliedChangeMask = runtimeSegment.lastAppliedChangeMask;
        appliedSegment.lastAppliedChangeClass = runtimeSegment.lastAppliedChangeClass;
        appliedSegment.appliedStateVersion = runtimeSegment.appliedStateVersion;
        appliedSegment.offPixelsCleared = runtimeSegment.offPixelsCleared;
        snapshot.segments.push_back(std::move(appliedSegment));
    }

    return snapshot;
}

void RenderPipeline::markPipelineChange(const RenderStateChange changeMask)
{
    ++runtimeStateVersion_;
    lastAppliedChangeMask_ = changeMask;
    lastAppliedChangeClass_ = classifyRenderStateChange(changeMask);
    telemetry_.lastAppliedChangeMask = lastAppliedChangeMask_;
    telemetry_.lastAppliedChangeClass = lastAppliedChangeClass_;
}

void RenderPipeline::markRuntimeSegmentChange(RenderSegmentState& runtimeSegment, const RenderStateChange changeMask)
{
    markPipelineChange(changeMask);
    runtimeSegment.lastAppliedChangeMask = changeMask;
    runtimeSegment.lastAppliedChangeClass = lastAppliedChangeClass_;
    runtimeSegment.appliedStateVersion = runtimeStateVersion_;
}

RenderSegmentState* RenderPipeline::findRuntimeSegment(const std::string_view key)
{
    const auto iterator = runtimeSegments_.find(std::string(key));
    if (iterator == runtimeSegments_.end())
    {
        return nullptr;
    }

    return &iterator->second;
}

const RenderSegmentState* RenderPipeline::findRuntimeSegment(const std::string_view key) const
{
    const auto iterator = runtimeSegments_.find(std::string(key));
    if (iterator == runtimeSegments_.end())
    {
        return nullptr;
    }

    return &iterator->second;
}

void RenderPipeline::refreshRuntimeSegmentPixels(RenderSegmentState& runtimeSegment)
{
    const std::optional<PixelView> pixels = pixelsForSegment(runtimeSegment.segmentKey);
    if (!pixels.has_value())
    {
        runtimeSegment.pixelChunks.clear();
        runtimeSegment.pixels = PixelView{};
        return;
    }

    const auto chunks = pixels->chunks();
    runtimeSegment.pixelChunks.assign(chunks.begin(), chunks.end());
    runtimeSegment.pixels = PixelView(
        std::span<PixelView::ChunkType>(runtimeSegment.pixelChunks.data(), runtimeSegment.pixelChunks.size()));
}

void RenderPipeline::refreshAllRuntimeSegmentPixels()
{
    for (auto& [segmentKey, runtimeSegment] : runtimeSegments_)
    {
        (void)segmentKey;
        refreshRuntimeSegmentPixels(runtimeSegment);
    }
}

bool RenderPipeline::upsertRuntimeSegment(const ConfiguredRenderSegmentState& configuredSegment)
{
    if (configuredSegment.segmentKey.empty())
    {
        return false;
    }

    RenderSegmentState& runtimeSegment = runtimeSegments_[configuredSegment.segmentKey];
    runtimeSegment.segmentKey = configuredSegment.segmentKey;
    runtimeSegment.renderMode = configuredSegment.renderMode;
    runtimeSegment.selectedPaletteSource = configuredSegment.paletteSource;
    runtimeSegment.configuredEffectAssignment = configuredSegment.effectAssignment;
    runtimeSegment.palette = resolvePalette(configuredSegment.paletteSource);

    ResolvedEffectAssignment resolved = resolveEffectAssignment(configuredSegment.effectAssignment);
    runtimeSegment.resolvedEffectId = resolved.state.resolvedEffectId;
    runtimeSegment.resolvedSourceModule = resolved.state.resolvedSourceModule;
    runtimeSegment.fallbackReason = resolved.state.fallbackReason;
    runtimeSegment.resolvedCatalogVersion = resolved.state.resolvedCatalogVersion;
    runtimeSegment.requestedEffectAvailable = resolved.state.requestedEffectAvailable;
    runtimeSegment.usingFallback = resolved.state.usingFallback;
    runtimeSegment.instance = std::move(resolved.state.instance);
    if (runtimeSegment.instance != nullptr)
    {
        std::vector<std::pair<std::string_view, Render::EffectParameterValue>> parameters;
        parameters.reserve(configuredSegment.effectAssignment.parameterValues.size());
        for (const RenderEffectParameterDto& parameter : configuredSegment.effectAssignment.parameterValues)
        {
            parameters.emplace_back(parameter.id, parameter.value);
        }

        runtimeSegment.instance->setParameters(parameters);
        runtimeSegment.instance->resetRuntimeState();
    }

    runtimeSegment.renderedFrames = 0;
    runtimeSegment.nextFrameDueAtMs = 0;
    runtimeSegment.offPixelsCleared = false;
    refreshRuntimeSegmentPixels(runtimeSegment);
    markRuntimeSegmentChange(runtimeSegment, RenderStateChange::SegmentAdded);
    return true;
}

bool RenderPipeline::deleteRuntimeSegment(const std::string_view segmentKey)
{
    return runtimeSegments_.erase(std::string(segmentKey)) != 0;
}

bool RenderPipeline::setRuntimeSegmentRenderMode(const std::string_view segmentKey, const SegmentRenderMode renderMode)
{
    RenderSegmentState* runtimeSegment = findRuntimeSegment(segmentKey);
    if (runtimeSegment == nullptr)
    {
        return false;
    }

    runtimeSegment->renderMode = renderMode;
    runtimeSegment->renderedFrames = 0;
    runtimeSegment->nextFrameDueAtMs = 0;
    runtimeSegment->offPixelsCleared = false;
    if (runtimeSegment->instance != nullptr)
    {
        runtimeSegment->instance->resetRuntimeState();
    }

    markRuntimeSegmentChange(*runtimeSegment, RenderStateChange::RenderMode);
    return true;
}

bool RenderPipeline::setRuntimeSegmentPalette(std::string_view segmentKey, const PaletteSourceConfig& paletteSource)
{
    RenderSegmentState* runtimeSegment = findRuntimeSegment(segmentKey);
    if (runtimeSegment == nullptr)
    {
        return false;
    }

    runtimeSegment->palette = resolvePalette(paletteSource);
    runtimeSegment->renderedFrames = 0;
    runtimeSegment->nextFrameDueAtMs = 0;
    runtimeSegment->offPixelsCleared = false;
    runtimeSegment->selectedPaletteSource = paletteSource;
    markRuntimeSegmentChange(*runtimeSegment, RenderStateChange::PaletteSelection);
    return true;
}

bool RenderPipeline::setRuntimeSegmentEffect(std::string_view segmentKey, const std::string& effectId)
{
    RenderSegmentState* runtimeSegment = findRuntimeSegment(segmentKey);
    if (runtimeSegment == nullptr)
    {
        return false;
    }

    ConfiguredRenderEffectAssignment assignment;
    assignment.requestedEffectId = effectId;
    ResolvedEffectAssignment resolved = resolveEffectAssignment(assignment);
    runtimeSegment->configuredEffectAssignment.requestedEffectId = effectId;
    runtimeSegment->configuredEffectAssignment.parameterValues.clear();
    runtimeSegment->resolvedEffectId = resolved.state.resolvedEffectId;
    runtimeSegment->resolvedSourceModule = resolved.state.resolvedSourceModule;
    runtimeSegment->fallbackReason = resolved.state.fallbackReason;
    runtimeSegment->resolvedCatalogVersion = resolved.state.resolvedCatalogVersion;
    runtimeSegment->requestedEffectAvailable = resolved.state.requestedEffectAvailable;
    runtimeSegment->usingFallback = resolved.state.usingFallback;
    runtimeSegment->instance = std::move(resolved.state.instance);
    runtimeSegment->renderedFrames = 0;
    runtimeSegment->nextFrameDueAtMs = 0;
    runtimeSegment->offPixelsCleared = false;
    if (runtimeSegment->instance != nullptr)
    {
        runtimeSegment->instance->resetRuntimeState();
    }

    markRuntimeSegmentChange(*runtimeSegment, RenderStateChange::EffectSelection);
    return true;
}

bool RenderPipeline::setRuntimeSegmentEffectParameters(std::string_view segmentKey,
                                                       const std::span<const RenderEffectParameterDto> effectParameters)
{
    RenderSegmentState* runtimeSegment = findRuntimeSegment(segmentKey);
    if (runtimeSegment == nullptr)
    {
        return false;
    }

    if (runtimeSegment->instance == nullptr)
    {
        return true;
    }

    std::vector<std::pair<std::string_view, Render::EffectParameterValue>> parameters;
    parameters.reserve(effectParameters.size());
    runtimeSegment->configuredEffectAssignment.parameterValues.assign(effectParameters.begin(), effectParameters.end());
    for (const RenderEffectParameterDto& parameter : effectParameters)
    {
        parameters.emplace_back(parameter.id, parameter.value);
    }

    runtimeSegment->instance->setParameters(parameters);
    runtimeSegment->instance->resetRuntimeState();
    runtimeSegment->renderedFrames = 0;
    runtimeSegment->nextFrameDueAtMs = 0;
    runtimeSegment->offPixelsCleared = false;
    markRuntimeSegmentChange(*runtimeSegment, RenderStateChange::EffectParameters);
    return true;
}

bool RenderPipeline::setRuntimeSegmentDisplay(std::string_view segmentKey, const std::span<const Color> colors)
{
    RenderSegmentState* runtimeSegment = findRuntimeSegment(segmentKey);
    if (runtimeSegment == nullptr)
    {
        return false;
    }

    if (runtimeSegment->renderMode != SegmentRenderMode::External)
    {
        return true;
    }

    if (runtimeSegment->pixels.size() == 0)
    {
        refreshRuntimeSegmentPixels(*runtimeSegment);
    }

    if (runtimeSegment->pixels.size() == 0)
    {
        return true;
    }

    copyDisplayBufferToPixels(colors, runtimeSegment->pixels);
    runtimeSegment->offPixelsCleared = false;
    markRuntimeSegmentChange(*runtimeSegment, RenderStateChange::None);
    pendingOutputShow_ = true;
    return true;
}

RenderPipeline::ResolvedEffectAssignment
RenderPipeline::resolveEffectAssignment(const ConfiguredRenderEffectAssignment& assignment) const
{
    ResolvedEffectAssignment resolved;
    resolved.state.configured = assignment;
    resolved.state.resolvedEffectId = std::string(FallbackEffectId);
    resolved.state.resolvedSourceModule = std::string(FallbackEffectSourceModule);
    resolved.state.resolvedCatalogVersion = effectManager_ == nullptr ? 0 : effectManager_->catalogVersion();

    if (effectManager_ != nullptr && !assignment.requestedEffectId.empty())
    {
        const Render::EffectRegistration* registration = effectManager_->find(assignment.requestedEffectId);
        if (registration != nullptr)
        {
            resolved.state.requestedEffectAvailable = true;
            resolved.state.resolvedEffectId = registration->id;
            resolved.state.resolvedSourceModule = registration->sourceModule;
            resolved.state.instance = registration->createInstance();
            if (resolved.state.instance != nullptr)
            {
                resolved.state.usingFallback = false;
                return resolved;
            }

            resolved.state.fallbackReason = "factory-failed";
        }
        else
        {
            resolved.state.fallbackReason = "missing-effect";
        }
    }
    else if (assignment.requestedEffectId.empty())
    {
        resolved.state.fallbackReason = "empty-request";
    }
    else
    {
        resolved.state.fallbackReason = "catalog-unavailable";
    }

    if (effectManager_ != nullptr)
    {
        const Render::EffectRegistration* fallbackRegistration = effectManager_->find(FallbackEffectId);
        if (fallbackRegistration != nullptr)
        {
            resolved.state.resolvedEffectId = fallbackRegistration->id;
            resolved.state.resolvedSourceModule = fallbackRegistration->sourceModule;
            resolved.state.instance = fallbackRegistration->createInstance();
            if (resolved.state.instance != nullptr)
            {
                return resolved;
            }
        }
    }

    resolved.state.resolvedEffectId = std::string(EmergencyFallbackEffectId);
    resolved.state.resolvedSourceModule = std::string(EmergencyFallbackEffectSourceModule);
    resolved.state.instance = std::make_unique<Render::FillEffect>();
    return resolved;
}

RuntimePaletteHandle RenderPipeline::resolvePalette(const PaletteSourceConfig& paletteSource) const
{
    RuntimePaletteHandle palette = buildRuntimePaletteFromDefinition(paletteSource);
    if (palette)
    {
        return palette;
    }

    PaletteSourceConfig fallbackSource;
    fallbackSource.kind = PaletteSourceKind::Stops;
    fallbackSource.stops = std::string(EmergencyFallbackPaletteStops);
    return buildRuntimePaletteFromDefinition(fallbackSource);
}

bool RenderPipeline::addOrUpdateOutput(const AddOutputRenderCommand& command)
{
    const std::string_view outputKey = outputConfigKey(command.outputConfig);
    if (outputKey.empty())
    {
        return false;
    }

    const auto existingIterator = std::find_if(outputsConfig_.outputs.begin(), outputsConfig_.outputs.end(),
                                               [outputKey](const OutputConfig& outputConfig)
                                               { return outputConfigKey(outputConfig) == outputKey; });

    if (existingIterator == outputsConfig_.outputs.end())
    {
        outputsConfig_.outputs.push_back(command.outputConfig);
    }
    else
    {
        *existingIterator = command.outputConfig;
    }

    outputGeneration_ = command.outputGeneration;
    mappingGeneration_ = command.mappingGeneration;

    if (!reconfigureFromOutputsConfig(outputsConfig_))
    {
        return false;
    }

    refreshAllRuntimeSegmentPixels();
    markPipelineChange(RenderStateChange::OutputTopology | RenderStateChange::SegmentTopology);
    for (auto& [segmentKey, runtimeSegment] : runtimeSegments_)
    {
        (void)segmentKey;
        markRuntimeSegmentChange(runtimeSegment,
                                 RenderStateChange::OutputTopology | RenderStateChange::SegmentTopology);
    }
    return true;
}

bool RenderPipeline::deleteOutput(const DeleteOutputRenderCommand& command)
{
    std::erase_if(outputsConfig_.outputs, [&command](const OutputConfig& outputConfig)
                  { return outputConfigKey(outputConfig) == command.outputKey; });

    removeSegmentsMappedToOutput(command.outputKey);
    outputGeneration_ = command.outputGeneration;
    mappingGeneration_ = command.mappingGeneration;

    if (!reconfigureFromOutputsConfig(outputsConfig_))
    {
        return false;
    }

    refreshAllRuntimeSegmentPixels();
    markPipelineChange(RenderStateChange::OutputTopology | RenderStateChange::SegmentTopology);
    for (auto& [segmentKey, runtimeSegment] : runtimeSegments_)
    {
        (void)segmentKey;
        markRuntimeSegmentChange(runtimeSegment,
                                 RenderStateChange::OutputTopology | RenderStateChange::SegmentTopology);
    }
    return true;
}

bool RenderPipeline::addOrUpdateSegment(const AddSegmentRenderCommand& command)
{
    if (command.configuredSegment.segmentKey.empty())
    {
        return false;
    }

    if (command.segmentDefinition.has_value())
    {
        if (!segmentDefinitionReferencesKnownOutputs(*command.segmentDefinition))
        {
            return false;
        }

        const auto existingIterator =
            std::find_if(segmentConfig_.segments.begin(), segmentConfig_.segments.end(),
                         [&command](const SegmentDefinitionConfig& segmentDefinition)
                         { return segmentDefinition.key == command.configuredSegment.segmentKey; });

        if (existingIterator == segmentConfig_.segments.end())
        {
            segmentConfig_.segments.push_back(*command.segmentDefinition);
        }
        else
        {
            *existingIterator = *command.segmentDefinition;
        }

        mappingGeneration_ = command.mappingGeneration;
        rebuildResolver();
        refreshAllRuntimeSegmentPixels();
        for (auto& [segmentKey, runtimeSegment] : runtimeSegments_)
        {
            (void)segmentKey;
            markRuntimeSegmentChange(runtimeSegment, RenderStateChange::SegmentTopology);
        }
    }
    else if (!segmentConfig_.segments.empty())
    {
        const bool segmentDefinitionExists =
            std::any_of(segmentConfig_.segments.begin(), segmentConfig_.segments.end(),
                        [&command](const SegmentDefinitionConfig& segmentDefinition)
                        { return segmentDefinition.key == command.configuredSegment.segmentKey; });
        if (!segmentDefinitionExists)
        {
            return false;
        }
    }

    return upsertRuntimeSegment(command.configuredSegment);
}

bool RenderPipeline::deleteSegment(const DeleteSegmentRenderCommand& command)
{
    std::erase_if(segmentConfig_.segments, [&command](const SegmentDefinitionConfig& segmentDefinition)
                  { return segmentDefinition.key == command.segmentKey; });
    if (!deleteRuntimeSegment(command.segmentKey))
    {
        return false;
    }
    mappingGeneration_ = command.mappingGeneration;
    rebuildResolver();
    refreshAllRuntimeSegmentPixels();
    markPipelineChange(RenderStateChange::SegmentRemoved | RenderStateChange::SegmentTopology);
    return true;
}

bool RenderPipeline::setSegmentRenderMode(const SetSegmentRenderModeRenderCommand& command)
{
    return setRuntimeSegmentRenderMode(command.segmentKey, command.renderMode);
}

bool RenderPipeline::setSegmentPalette(const SetSegmentPaletteRenderCommand& command)
{
    return setRuntimeSegmentPalette(command.segmentKey, command.paletteSource);
}

bool RenderPipeline::setSegmentEffect(const SetSegmentEffectRenderCommand& command)
{
    return setRuntimeSegmentEffect(command.segmentKey, command.effectId);
}

bool RenderPipeline::setSegmentEffectParameters(const SetSegmentEffectParametersRenderCommand& command)
{
    return setRuntimeSegmentEffectParameters(command.segmentKey, command.effectParameters);
}

bool RenderPipeline::setSegmentDisplay(const SetSegmentDisplayRenderCommand& command)
{
    if (!setRuntimeSegmentDisplay(command.segmentKey, command.colors))
    {
        return false;
    }

    return true;
}

void RenderPipeline::scheduleNextFrame(RenderSegmentState& runtimeSegment, const uint32_t nowMs,
                                       const uint32_t nextFrameDueInMs)
{
    if (runtimeSegment.nextFrameDueAtMs == 0)
    {
        runtimeSegment.nextFrameDueAtMs = nowMs + nextFrameDueInMs;
    }
    else
    {
        runtimeSegment.nextFrameDueAtMs += nextFrameDueInMs;
    }
}

bool RenderPipeline::loop(uint32_t nowMs)
{
    if (!drainCommandQueue())
    {
        return false;
    }

    if (!initialized_)
    {
        initialized_ = renderingManager_.ready() && paletteManager_.ready() && resolver_ != nullptr;
        if (!initialized_)
        {
            return false;
        }
    }

    if (runtimeSegments_.empty())
    {
        telemetry_.nextFrameDueAtMs = 0;
        return false;
    }

    return renderDueFrame(nowMs);
}

bool RenderPipeline::drainCommandQueue()
{
    RenderCommandBatch commands;
    while (renderCommandQueue_.tryDequeue(commands))
    {
        for (RenderCommandPtr& command : commands)
        {
            if (command == nullptr || !applyCommand(*command))
            {
                return false;
            }

            command.reset();
        }

        commands.clear();
    }

    return true;
}

bool RenderPipeline::applyCommand(const RenderCommand& command)
{
    switch (command.typeCode())
    {
        case RenderCommandType::AddOutput:
            return addOrUpdateOutput(static_cast<const AddOutputRenderCommand&>(command));

        case RenderCommandType::DeleteOutput:
            return deleteOutput(static_cast<const DeleteOutputRenderCommand&>(command));

        case RenderCommandType::AddSegment:
            return addOrUpdateSegment(static_cast<const AddSegmentRenderCommand&>(command));

        case RenderCommandType::DeleteSegment:
            return deleteSegment(static_cast<const DeleteSegmentRenderCommand&>(command));

        case RenderCommandType::SetSegmentRenderMode:
            return setSegmentRenderMode(static_cast<const SetSegmentRenderModeRenderCommand&>(command));

        case RenderCommandType::SetSegmentPalette:
            return setSegmentPalette(static_cast<const SetSegmentPaletteRenderCommand&>(command));

        case RenderCommandType::SetSegmentEffect:
            return setSegmentEffect(static_cast<const SetSegmentEffectRenderCommand&>(command));

        case RenderCommandType::SetSegmentEffectParameters:
            return setSegmentEffectParameters(static_cast<const SetSegmentEffectParametersRenderCommand&>(command));

        case RenderCommandType::SetSegmentDisplay:
            return setSegmentDisplay(static_cast<const SetSegmentDisplayRenderCommand&>(command));
    }

    return false;
}

bool RenderPipeline::segmentDefinitionReferencesKnownOutputs(const SegmentDefinitionConfig& segmentDefinition) const
{
    return std::all_of(segmentDefinition.runs.begin(), segmentDefinition.runs.end(),
                       [this](const SegmentRunConfig& run)
                       {
                           return std::any_of(outputsConfig_.outputs.begin(), outputsConfig_.outputs.end(),
                                              [&run](const OutputConfig& outputConfig)
                                              { return outputConfigKey(outputConfig) == run.outputKey; }) ||
                                  std::any_of(outputDescriptors_.begin(), outputDescriptors_.end(),
                                              [&run](const OutputDescriptor& descriptor)
                                              { return descriptor.key == run.outputKey; });
                       });
}

void RenderPipeline::removeSegmentsMappedToOutput(std::string_view outputKey)
{
    std::vector<std::string> removedSegmentKeys;

    std::erase_if(segmentConfig_.segments,
                  [&removedSegmentKeys, outputKey](const SegmentDefinitionConfig& segmentDefinition)
                  {
                      const bool referencesOutput =
                          std::any_of(segmentDefinition.runs.begin(), segmentDefinition.runs.end(),
                                      [outputKey](const SegmentRunConfig& run) { return run.outputKey == outputKey; });
                      if (referencesOutput)
                      {
                          removedSegmentKeys.push_back(segmentDefinition.key);
                      }

                      return referencesOutput;
                  });

    for (const std::string& segmentKey : removedSegmentKeys)
    {
        (void)deleteRuntimeSegment(segmentKey);
    }

    rebuildResolver();
    refreshAllRuntimeSegmentPixels();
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

lw::IPixelBus<Color>* RenderPipeline::findOutputBus(std::string_view key)
{
    const auto iterator = outputBuses_.find(std::string(key));
    if (iterator == outputBuses_.end())
    {
        return nullptr;
    }

    return iterator->second.get();
}

const lw::IPixelBus<Color>* RenderPipeline::findOutputBus(std::string_view key) const
{
    const auto iterator = outputBuses_.find(std::string(key));
    if (iterator == outputBuses_.end())
    {
        return nullptr;
    }

    return iterator->second.get();
}

void RenderPipeline::adoptOutputOwnership(OutputBuildResult& buildResult)
{
    outputDescriptors_.clear();
    outputBuses_.clear();
    outputDescriptors_.reserve(buildResult.outputs.size());

    for (BuiltOutput& output : buildResult.outputs)
    {
        outputDescriptors_.push_back(output.descriptor);

        std::unique_ptr<lw::IPixelBus<Color>> bus = output.releaseBus();
        lw::IPixelBus<Color>* busPtr = bus.get();
        if (bus != nullptr && !output.descriptor.key.empty())
        {
            outputBuses_[output.descriptor.key] = std::move(bus);
        }

        output.bindBus(busPtr);
    }
}

void RenderPipeline::clearPixels(PixelView& pixels)
{
    for (std::size_t index = 0; index < pixels.size(); ++index)
    {
        pixels[index] = Color{};
    }
}

void RenderPipeline::copyDisplayBufferToPixels(const std::span<const Color> colors, PixelView& pixels)
{
    const std::size_t copyCount = std::min(colors.size(), static_cast<std::size_t>(pixels.size()));
    for (std::size_t index = 0; index < copyCount; ++index)
    {
        pixels[index] = colors[index];
    }

    for (std::size_t index = copyCount; index < pixels.size(); ++index)
    {
        pixels[index] = Color{};
    }
}

bool RenderPipeline::showOutputs()
{
    for (std::size_t index = 0; index < outputDescriptors_.size(); ++index)
    {
        const OutputDescriptor& output = outputDescriptors_[index];
        lw::IPixelBus<Color>* bus = findOutputBus(output.key);
        if (!output.enabled || !output.isAddressable() || bus == nullptr)
        {
            consecutiveBusySkips_[index] = 0;
            continue;
        }

        if (!bus->isReadyToUpdate())
        {
            ++telemetry_.showSkippedBusyTotal;
            ++consecutiveBusySkips_[index];
            if (consecutiveBusySkips_[index] == (RenderingBusySkipBudget + 1U))
            {
                ++telemetry_.busyWarningTotal;
            }
            continue;
        }

        bus->show();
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

    for (auto& [segmentKey, runtimeSegment] : runtimeSegments_)
    {
        (void)segmentKey;

        if (runtimeSegment.renderMode == SegmentRenderMode::Off)
        {
            runtimeSegment.nextFrameDueAtMs = 0;
            if (!runtimeSegment.offPixelsCleared && runtimeSegment.pixels.size() != 0)
            {
                clearPixels(runtimeSegment.pixels);
                runtimeSegment.offPixelsCleared = true;
                pendingOutputShow_ = true;
            }
            continue;
        }

        runtimeSegment.offPixelsCleared = false;

        if (runtimeSegment.renderMode == SegmentRenderMode::External)
        {
            runtimeSegment.nextFrameDueAtMs = 0;
            continue;
        }

        if (runtimeSegment.nextFrameDueAtMs != 0 && nowMs < runtimeSegment.nextFrameDueAtMs)
        {
            nextFrameDueAtMs = nextFrameDueAtMs == 0 ? runtimeSegment.nextFrameDueAtMs
                                                     : std::min(nextFrameDueAtMs, runtimeSegment.nextFrameDueAtMs);
            continue;
        }

        if (!runtimeSegment.palette)
        {
            scheduleNextFrame(runtimeSegment, nowMs, ResourceRetryDelayMs);
            nextFrameDueAtMs = nextFrameDueAtMs == 0 ? runtimeSegment.nextFrameDueAtMs
                                                     : std::min(nextFrameDueAtMs, runtimeSegment.nextFrameDueAtMs);
            continue;
        }

        if (runtimeSegment.pixels.size() == 0 || runtimeSegment.instance == nullptr)
        {
            scheduleNextFrame(runtimeSegment, nowMs, ResourceRetryDelayMs);
            nextFrameDueAtMs = nextFrameDueAtMs == 0 ? runtimeSegment.nextFrameDueAtMs
                                                     : std::min(nextFrameDueAtMs, runtimeSegment.nextFrameDueAtMs);
            continue;
        }

        const uint32_t nextFrameDueInMs = runtimeSegment.instance->render(
            runtimeSegment.pixels, *runtimeSegment.palette, runtimeSegment.renderedFrames);
        ++runtimeSegment.renderedFrames;
        scheduleNextFrame(runtimeSegment, nowMs, nextFrameDueInMs);
        nextFrameDueAtMs = nextFrameDueAtMs == 0 ? runtimeSegment.nextFrameDueAtMs
                                                 : std::min(nextFrameDueAtMs, runtimeSegment.nextFrameDueAtMs);
        renderedAny = true;
    }

    telemetry_.nextFrameDueAtMs = nextFrameDueAtMs;

    if (!renderedAny && !pendingOutputShow_)
    {
        return false;
    }

    showOutputs();
    pendingOutputShow_ = false;

    telemetry_.lastFrameStartedAtMs = nowMs;
    if (renderedAny)
    {
        ++telemetry_.renderedFramesTotal;
    }

    return true;
}

} // namespace PicoLED