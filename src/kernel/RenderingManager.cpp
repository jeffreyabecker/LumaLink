#include "kernel/RenderingManager.h"

#include <algorithm>
#include <functional>
#include <utility>

#include "kernel/EffectManager.h"

namespace
{

constexpr const char* OutputsModuleName = "outputs";
constexpr const char* SegmentModuleName = "segments";
constexpr const char* RenderStateModuleName = "render-state";
constexpr std::string_view AllSegmentsWildcard = "*";

[[nodiscard]] std::string_view outputConfigKey(const PicoLED::OutputConfig& outputConfig)
{
    return std::visit([](const auto& concreteConfig) -> std::string_view { return concreteConfig.key; },
                      outputConfig.value);
}

[[nodiscard]] PicoLED::SegmentRenderStateConfig makeDefaultSegmentRenderStateConfig(const std::string_view segmentKey)
{
    PicoLED::SegmentRenderStateConfig segment;
    segment.segmentKey = segmentKey;
    return segment;
}

[[nodiscard]] PicoLED::ConfiguredRenderSegmentState
makeDefaultConfiguredRenderSegment(const std::string_view segmentKey)
{
    PicoLED::ConfiguredRenderSegmentState segment;
    segment.segmentKey = segmentKey;
    return segment;
}

[[nodiscard]] PicoLED::RenderStateConfig normalizeRenderStateConfig(const PicoLED::SegmentConfig& segmentConfig,
                                                                    const PicoLED::RenderStateConfig& persisted)
{
    PicoLED::RenderStateConfig normalized;

    if (!segmentConfig.segments.empty())
    {
        normalized.segments.reserve(segmentConfig.segments.size());
        for (const PicoLED::SegmentDefinitionConfig& definition : segmentConfig.segments)
        {
            const auto iterator = std::find_if(persisted.segments.begin(), persisted.segments.end(),
                                               [&definition](const PicoLED::SegmentRenderStateConfig& segment)
                                               { return segment.segmentKey == definition.key; });

            if (iterator != persisted.segments.end())
            {
                normalized.segments.push_back(*iterator);
            }
            else
            {
                normalized.segments.push_back(makeDefaultSegmentRenderStateConfig(definition.key));
            }
        }

        return normalized;
    }

    normalized = persisted;
    return normalized;
}

[[nodiscard]] PicoLED::RenderStateConfig buildRenderStateConfig(
    const std::span<const PicoLED::ConfiguredRenderSegmentState> segments,
    const std::function<PicoLED::SegmentRenderStateConfig(const PicoLED::ConfiguredRenderSegmentState&)>&
        convertSegment)
{
    PicoLED::RenderStateConfig config;
    config.segments.reserve(segments.size());

    for (const PicoLED::ConfiguredRenderSegmentState& segment : segments)
    {
        config.segments.push_back(convertSegment(segment));
    }

    return config;
}

[[nodiscard]] bool containsConfiguredSegment(const std::span<const PicoLED::ConfiguredRenderSegmentState> segments,
                                             const std::string_view segmentKey)
{
    return std::any_of(segments.begin(), segments.end(),
                       [segmentKey](const PicoLED::ConfiguredRenderSegmentState& segment)
                       { return segment.segmentKey == segmentKey; });
}

[[nodiscard]] const PicoLED::ConfiguredRenderSegmentState*
findConfiguredSegment(const std::span<const PicoLED::ConfiguredRenderSegmentState> segments,
                      const std::string_view segmentKey)
{
    const auto iterator = std::find_if(segments.begin(), segments.end(),
                                       [segmentKey](const PicoLED::ConfiguredRenderSegmentState& segment)
                                       { return segment.segmentKey == segmentKey; });

    if (iterator == segments.end())
    {
        return nullptr;
    }

    return &(*iterator);
}

[[nodiscard]] bool isHexColorString(const std::string& value)
{
    if (value.size() != 7 || value[0] != '#')
    {
        return false;
    }

    return std::all_of(value.begin() + 1, value.end(),
                       [](const char character)
                       {
                           return (character >= '0' && character <= '9') || (character >= 'a' && character <= 'f') ||
                                  (character >= 'A' && character <= 'F');
                       });
}

void publishRenderCommands(PicoLED::IRenderCommandQueue* renderCommandQueue, PicoLED::RenderCommandBatch&& commandBatch)
{
    if (renderCommandQueue == nullptr || commandBatch.empty())
    {
        return;
    }

    (void)renderCommandQueue->enqueue(std::move(commandBatch));
}

} // namespace

namespace PicoLED
{

RenderingManager::RenderingManager(ConfigurationManager& configurationManager)
    : configurationManager_(configurationManager)
{
}

void RenderingManager::bindEffectManager(const EffectManager& effectManager)
{
    effectManager_ = &effectManager;
}

void RenderingManager::bindRenderCommandQueue(IRenderCommandQueue& renderCommandQueue)
{
    renderCommandQueue_ = &renderCommandQueue;

    if (initialized_)
    {
        publishFullState();
    }
}

bool RenderingManager::begin()
{
    if (initialized_)
    {
        return true;
    }

    if (!configurationManager_.ready())
    {
        return false;
    }

    outputsConfig_ = configurationManager_.read<OutputsConfig>(OutputsModuleName);
    segmentConfig_ = configurationManager_.read<SegmentConfig>(SegmentModuleName);
    const RenderStateConfig persistedRenderState = configurationManager_.read<RenderStateConfig>(RenderStateModuleName);

    ConfiguredRenderStateStore candidate;
    if (!segmentConfig_.segments.empty())
    {
        for (const SegmentDefinitionConfig& definition : segmentConfig_.segments)
        {
            const auto iterator =
                std::find_if(persistedRenderState.segments.begin(), persistedRenderState.segments.end(),
                             [&definition](const SegmentRenderStateConfig& segment)
                             { return segment.segmentKey == definition.key; });

            if (iterator != persistedRenderState.segments.end())
            {
                (void)candidate.upsertSegment(toConfiguredRenderSegment(*iterator));
            }
            else
            {
                (void)candidate.upsertSegment(makeDefaultConfiguredRenderSegment(definition.key));
            }
        }
    }
    else
    {
        for (const SegmentRenderStateConfig& persistedSegment : persistedRenderState.segments)
        {
            (void)candidate.upsertSegment(toConfiguredRenderSegment(persistedSegment));
        }
    }

    const RenderStateConfig normalizedRenderState =
        buildRenderStateConfig(candidate.segments(), [this](const ConfiguredRenderSegmentState& segment)
                               { return toSegmentRenderStateConfig(segment); });
    if (!(normalizedRenderState == persistedRenderState) &&
        !configurationManager_.write(RenderStateModuleName, normalizedRenderState))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    initialized_ = true;
    publishFullState();
    return initialized_;
}

bool RenderingManager::ready() const
{
    return initialized_;
}

uint32_t RenderingManager::stateVersion() const
{
    return configuredState_.stateVersion();
}

uint32_t RenderingManager::outputGeneration() const
{
    return configuredState_.outputGeneration();
}

uint32_t RenderingManager::mappingGeneration() const
{
    return configuredState_.mappingGeneration();
}

RenderStateConfig RenderingManager::configuredRenderState() const
{
    return buildRenderStateConfig(configuredState_.segments(), [this](const ConfiguredRenderSegmentState& segment)
                                  { return toSegmentRenderStateConfig(segment); });
}

const OutputsConfig& RenderingManager::configuredOutputs() const
{
    return outputsConfig_;
}

const SegmentConfig& RenderingManager::configuredSegments() const
{
    return segmentConfig_;
}

bool RenderingManager::upsertSegment(ConfiguredRenderSegmentState segment)
{
    if (!initialized_)
    {
        return false;
    }

    if (!segmentConfig_.segments.empty() && !hasSegmentDefinition(segment.segmentKey))
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.upsertSegment(std::move(segment)))
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::removeSegment(std::string_view segmentKey)
{
    if (!initialized_)
    {
        return false;
    }

    if (hasSegmentDefinition(segmentKey))
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.removeSegment(segmentKey))
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::clear()
{
    if (!initialized_)
    {
        return false;
    }

    if (!segmentConfig_.segments.empty())
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.clear())
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::setSegmentRenderMode(std::string_view segmentKey, const SegmentRenderMode renderMode)
{
    if (!initialized_)
    {
        return false;
    }

    const std::vector<std::string> targets = resolveSegmentMutationTargets(segmentKey);
    if (targets.empty())
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    bool changed = false;
    for (const std::string& target : targets)
    {
        changed = candidate.setSegmentRenderMode(target, renderMode) || changed;
    }

    if (!changed)
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::setSegmentPalette(std::string_view segmentKey, PaletteSourceConfig paletteSource)
{
    if (!initialized_)
    {
        return false;
    }

    const std::vector<std::string> targets = resolveSegmentMutationTargets(segmentKey);
    if (targets.empty())
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    bool changed = false;
    for (const std::string& target : targets)
    {
        changed = candidate.setSegmentPalette(target, paletteSource) || changed;
    }

    if (!changed)
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::setSegmentEffect(std::string_view segmentKey, std::string effectId,
                                        std::vector<RenderEffectParameterDto> effectParameters)
{
    if (!initialized_)
    {
        return false;
    }

    ConfiguredRenderEffectAssignment normalizedAssignment;
    if (!normalizeEffectAssignment(std::move(effectId), std::move(effectParameters), normalizedAssignment))
    {
        return false;
    }

    const std::vector<std::string> targets = resolveSegmentMutationTargets(segmentKey);
    if (targets.empty())
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    bool changed = false;
    for (const std::string& target : targets)
    {
        changed = candidate.setSegmentEffect(target, normalizedAssignment.requestedEffectId,
                                             normalizedAssignment.parameterValues) ||
                  changed;
    }

    if (!changed)
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::setSegmentOverlay(std::string_view segmentKey, std::string overlayId,
                                         std::vector<RenderEffectParameterDto> overlayParameters)
{
    if (!initialized_)
    {
        return false;
    }

    ConfiguredRenderEffectAssignment normalizedAssignment;
    if (!normalizeEffectAssignment(std::move(overlayId), std::move(overlayParameters), normalizedAssignment))
    {
        return false;
    }

    const std::vector<std::string> targets = resolveSegmentMutationTargets(segmentKey);
    if (targets.empty())
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    bool changed = false;
    for (const std::string& target : targets)
    {
        changed = candidate.setSegmentOverlay(target, normalizedAssignment.requestedEffectId,
                                              normalizedAssignment.parameterValues) ||
                  changed;
    }

    if (!changed)
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::setSegmentDisplay(std::string_view segmentKey, std::vector<Color> colors)
{
    if (!initialized_ || renderCommandQueue_ == nullptr)
    {
        return false;
    }

    const std::vector<std::string> targets = resolveSegmentMutationTargets(segmentKey);
    if (targets.empty())
    {
        return false;
    }

    RenderCommandBatch commands;
    commands.reserve(targets.size());
    for (const std::string& target : targets)
    {
        commands.push_back(std::make_unique<SetSegmentDisplayRenderCommand>(target, colors));
    }

    publishRenderCommands(renderCommandQueue_, std::move(commands));
    return true;
}

bool RenderingManager::replaceRenderStateConfig(RenderStateConfig renderStateConfig)
{
    if (!initialized_)
    {
        return false;
    }

    const RenderStateConfig normalizedConfig = normalizeRenderStateConfig(segmentConfig_, renderStateConfig);
    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    const std::span<const ConfiguredRenderSegmentState> currentSegments = configuredState_.segments();

    for (const ConfiguredRenderSegmentState& configuredSegment : currentSegments)
    {
        const bool stillPresent = std::any_of(normalizedConfig.segments.begin(), normalizedConfig.segments.end(),
                                              [&configuredSegment](const SegmentRenderStateConfig& segment)
                                              { return segment.segmentKey == configuredSegment.segmentKey; });
        if (!stillPresent)
        {
            (void)candidate.removeSegment(configuredSegment.segmentKey);
        }
    }

    for (const SegmentRenderStateConfig& segment : normalizedConfig.segments)
    {
        const ConfiguredRenderSegmentState configuredSegment = toConfiguredRenderSegment(segment);
        (void)candidate.upsertSegment(configuredSegment);
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::replaceOutputsConfig(OutputsConfig outputsConfig)
{
    if (!initialized_)
    {
        return false;
    }

    SegmentConfig nextSegmentConfig = segmentConfig_;
    ConfiguredRenderStateStore nextConfiguredState = configuredState_;
    std::vector<std::string> removedOutputs;

    for (const OutputConfig& previousOutput : outputsConfig_.outputs)
    {
        const std::string_view previousKey = outputConfigKey(previousOutput);
        const bool stillPresent = std::any_of(outputsConfig.outputs.begin(), outputsConfig.outputs.end(),
                                              [previousKey](const OutputConfig& currentOutput)
                                              { return outputConfigKey(currentOutput) == previousKey; });
        if (!stillPresent)
        {
            removedOutputs.emplace_back(previousKey);
            removeSegmentsMappedToOutput(previousKey, nextSegmentConfig, nextConfiguredState);
        }
    }

    const uint32_t nextOutputGeneration = configuredState_.outputGeneration() + 1U;
    const uint32_t nextMappingGeneration =
        configuredState_.mappingGeneration() +
        (nextSegmentConfig.segments.size() == segmentConfig_.segments.size() ? 0U : 1U);
    (void)nextConfiguredState.setTopologyGenerations(nextOutputGeneration, nextMappingGeneration);

    if (!configurationManager_.write(OutputsModuleName, outputsConfig))
    {
        return false;
    }

    if (nextSegmentConfig.segments.size() != segmentConfig_.segments.size() &&
        !configurationManager_.write(SegmentModuleName, nextSegmentConfig))
    {
        return false;
    }

    if (!persistConfiguredState(nextConfiguredState))
    {
        return false;
    }

    outputsConfig_ = std::move(outputsConfig);
    segmentConfig_ = std::move(nextSegmentConfig);
    configuredState_ = std::move(nextConfiguredState);

    if (renderCommandQueue_ != nullptr)
    {
        RenderCommandBatch commands;
        commands.reserve(removedOutputs.size() + outputsConfig_.outputs.size());

        for (const std::string& outputKey : removedOutputs)
        {
            commands.push_back(std::make_unique<DeleteOutputRenderCommand>(
                outputKey, configuredState_.outputGeneration(), configuredState_.mappingGeneration()));
        }

        for (const OutputConfig& outputConfigEntry : outputsConfig_.outputs)
        {
            commands.push_back(std::make_unique<AddOutputRenderCommand>(
                outputConfigEntry, configuredState_.outputGeneration(), configuredState_.mappingGeneration()));
        }

        publishRenderCommands(renderCommandQueue_, std::move(commands));
    }

    return true;
}

bool RenderingManager::replaceSegmentConfig(SegmentConfig segmentConfig)
{
    if (!initialized_)
    {
        return false;
    }

    for (const SegmentDefinitionConfig& definition : segmentConfig.segments)
    {
        if (!segmentDefinitionReferencesKnownOutputs(definition))
        {
            return false;
        }
    }

    if (!configurationManager_.write(SegmentModuleName, segmentConfig))
    {
        return false;
    }

    const SegmentConfig previousSegmentConfig = segmentConfig_;
    ConfiguredRenderStateStore candidate = configuredState_;
    for (const ConfiguredRenderSegmentState& configuredSegment : configuredState_.segments())
    {
        const bool stillDefined = std::any_of(segmentConfig.segments.begin(), segmentConfig.segments.end(),
                                              [&configuredSegment](const SegmentDefinitionConfig& definition)
                                              { return definition.key == configuredSegment.segmentKey; });
        if (!stillDefined)
        {
            (void)candidate.removeSegment(configuredSegment.segmentKey);
        }
    }

    for (const SegmentDefinitionConfig& definition : segmentConfig.segments)
    {
        if (!containsConfiguredSegment(candidate.segments(), definition.key))
        {
            (void)candidate.upsertSegment(makeDefaultConfiguredRenderSegment(definition.key));
        }
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    segmentConfig_ = std::move(segmentConfig);
    (void)candidate.setTopologyGenerations(configuredState_.outputGeneration(),
                                           configuredState_.mappingGeneration() + 1U);
    configuredState_ = std::move(candidate);

    if (renderCommandQueue_ != nullptr)
    {
        RenderCommandBatch commands;
        commands.reserve(previousSegmentConfig.segments.size() + segmentConfig_.segments.size());

        for (const SegmentDefinitionConfig& previousDefinition : previousSegmentConfig.segments)
        {
            const bool stillPresent = std::any_of(segmentConfig_.segments.begin(), segmentConfig_.segments.end(),
                                                  [&previousDefinition](const SegmentDefinitionConfig& definition)
                                                  { return definition.key == previousDefinition.key; });
            if (!stillPresent)
            {
                commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(previousDefinition.key,
                                                                                configuredState_.mappingGeneration()));
            }
        }

        const std::span<const ConfiguredRenderSegmentState> segments = configuredState_.segments();
        for (const SegmentDefinitionConfig& definition : segmentConfig_.segments)
        {
            const ConfiguredRenderSegmentState* configuredSegment = findConfiguredSegment(segments, definition.key);
            if (configuredSegment == nullptr)
            {
                continue;
            }

            commands.push_back(std::make_unique<AddSegmentRenderCommand>(
                *configuredSegment, std::optional<SegmentDefinitionConfig>(definition),
                configuredState_.mappingGeneration()));
        }

        publishRenderCommands(renderCommandQueue_, std::move(commands));
    }

    return true;
}

bool RenderingManager::hasOutputDefinition(const std::string_view outputKey) const
{
    return std::any_of(outputsConfig_.outputs.begin(), outputsConfig_.outputs.end(),
                       [outputKey](const OutputConfig& outputConfig)
                       { return outputConfigKey(outputConfig) == outputKey; });
}

bool RenderingManager::segmentDefinitionReferencesKnownOutputs(const SegmentDefinitionConfig& definition) const
{
    return std::all_of(definition.runs.begin(), definition.runs.end(), [this](const SegmentRunConfig& run)
                       { return !run.outputKey.empty() && hasOutputDefinition(run.outputKey); });
}

void RenderingManager::removeSegmentsMappedToOutput(std::string_view outputKey, SegmentConfig& segmentConfig,
                                                    ConfiguredRenderStateStore& configuredState) const
{
    std::vector<std::string> removedSegmentKeys;

    std::erase_if(segmentConfig.segments,
                  [&removedSegmentKeys, outputKey](const SegmentDefinitionConfig& definition)
                  {
                      const bool referencesOutput =
                          std::any_of(definition.runs.begin(), definition.runs.end(),
                                      [outputKey](const SegmentRunConfig& run) { return run.outputKey == outputKey; });
                      if (referencesOutput)
                      {
                          removedSegmentKeys.push_back(definition.key);
                      }

                      return referencesOutput;
                  });

    for (const std::string& segmentKey : removedSegmentKeys)
    {
        (void)configuredState.removeSegment(segmentKey);
    }
}

void RenderingManager::publishFullState()
{
    if (renderCommandQueue_ == nullptr)
    {
        return;
    }

    const std::span<const ConfiguredRenderSegmentState> segments = configuredState_.segments();
    RenderCommandBatch commands;
    commands.reserve(outputsConfig_.outputs.size() + segments.size() + 2U);

    for (const OutputConfig& outputConfigEntry : outputsConfig_.outputs)
    {
        commands.push_back(std::make_unique<AddOutputRenderCommand>(
            outputConfigEntry, configuredState_.outputGeneration(), configuredState_.mappingGeneration()));
    }

    if (segmentConfig_.segments.empty())
    {
        for (const ConfiguredRenderSegmentState& configuredSegment : segments)
        {
            commands.push_back(std::make_unique<AddSegmentRenderCommand>(configuredSegment, std::nullopt,
                                                                         configuredState_.mappingGeneration()));
        }

        appendRuntimeSyncCommands(commands, !segments.empty(), !segments.empty());

        publishRenderCommands(renderCommandQueue_, std::move(commands));
        return;
    }

    for (const SegmentDefinitionConfig& definition : segmentConfig_.segments)
    {
        const ConfiguredRenderSegmentState* configuredSegment = findConfiguredSegment(segments, definition.key);
        if (configuredSegment == nullptr)
        {
            continue;
        }

        commands.push_back(std::make_unique<AddSegmentRenderCommand>(*configuredSegment,
                                                                     std::optional<SegmentDefinitionConfig>(definition),
                                                                     configuredState_.mappingGeneration()));
    }

    appendRuntimeSyncCommands(commands, !segments.empty(), !segments.empty());

    publishRenderCommands(renderCommandQueue_, std::move(commands));
}

void RenderingManager::appendRuntimeSyncCommands(RenderCommandBatch& commands, const bool syncPalettes,
                                                 const bool syncEffects) const
{
    if (commands.empty())
    {
        return;
    }

    if (syncPalettes)
    {
        commands.push_back(std::make_unique<SyncPaletteStatesRenderCommand>());
    }

    if (syncEffects)
    {
        commands.push_back(std::make_unique<SyncEffectStatesRenderCommand>());
    }
}

void RenderingManager::appendSegmentSnapshot(const ConfiguredRenderSegmentState& segment,
                                             RenderCommandBatch& commands) const
{
    std::optional<SegmentDefinitionConfig> definition;
    const auto iterator = std::find_if(segmentConfig_.segments.begin(), segmentConfig_.segments.end(),
                                       [&segment](const SegmentDefinitionConfig& segmentDefinition)
                                       { return segmentDefinition.key == segment.segmentKey; });
    if (iterator != segmentConfig_.segments.end())
    {
        definition = *iterator;
    }

    commands.push_back(std::make_unique<AddSegmentRenderCommand>(segment, std::move(definition),
                                                                 configuredState_.mappingGeneration()));
}

void RenderingManager::publishConfiguredSegmentChanges(
    const std::vector<ConfiguredRenderSegmentState>& previousSegments,
    const std::vector<ConfiguredRenderSegmentState>& currentSegments)
{
    if (renderCommandQueue_ == nullptr)
    {
        return;
    }

    RenderCommandBatch commands;
    commands.reserve(previousSegments.size() + (currentSegments.size() * 6U));

    bool syncPalettes = false;
    bool syncEffects = false;

    for (const ConfiguredRenderSegmentState& previousSegment : previousSegments)
    {
        if (!containsConfiguredSegment(currentSegments, previousSegment.segmentKey))
        {
            commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(previousSegment.segmentKey,
                                                                            configuredState_.mappingGeneration()));
            syncPalettes = true;
            syncEffects = true;
        }
    }

    for (const ConfiguredRenderSegmentState& currentSegment : currentSegments)
    {
        const ConfiguredRenderSegmentState* previousSegment =
            findConfiguredSegment(previousSegments, currentSegment.segmentKey);
        if (previousSegment == nullptr)
        {
            appendSegmentSnapshot(currentSegment, commands);
            syncPalettes = true;
            syncEffects = true;
            continue;
        }

        const bool renderModeChanged = previousSegment->renderMode != currentSegment.renderMode;
        const bool paletteChanged =
            previousSegment->paletteSource.kind != currentSegment.paletteSource.kind ||
            previousSegment->paletteSource.stops != currentSegment.paletteSource.stops ||
            previousSegment->paletteSource.generatorId != currentSegment.paletteSource.generatorId ||
            previousSegment->paletteSource.params != currentSegment.paletteSource.params;
        const bool effectChanged =
            previousSegment->effectAssignment.requestedEffectId != currentSegment.effectAssignment.requestedEffectId;
        const bool effectParametersChanged =
            previousSegment->effectAssignment.parameterValues != currentSegment.effectAssignment.parameterValues;
        const bool overlayChanged =
            previousSegment->overlayAssignment.requestedEffectId != currentSegment.overlayAssignment.requestedEffectId;
        const bool overlayParametersChanged =
            previousSegment->overlayAssignment.parameterValues != currentSegment.overlayAssignment.parameterValues;
        const bool hasTopologyDefinition = hasSegmentDefinition(currentSegment.segmentKey);
        if (hasTopologyDefinition && (renderModeChanged || paletteChanged || effectChanged || effectParametersChanged ||
                                      overlayChanged || overlayParametersChanged))
        {
            appendSegmentSnapshot(currentSegment, commands);
            syncPalettes = true;
            syncEffects = true;
            continue;
        }

        if (overlayChanged || overlayParametersChanged)
        {
            appendSegmentSnapshot(currentSegment, commands);
            syncPalettes = true;
            syncEffects = true;
            continue;
        }

        if (renderModeChanged)
        {
            commands.push_back(std::make_unique<SetSegmentRenderModeRenderCommand>(currentSegment.segmentKey,
                                                                                   currentSegment.renderMode));
        }

        if (paletteChanged)
        {
            commands.push_back(std::make_unique<SetSegmentPaletteRenderCommand>(currentSegment.segmentKey,
                                                                                currentSegment.paletteSource));
            syncPalettes = true;
        }

        if (effectChanged)
        {
            commands.push_back(std::make_unique<SetSegmentEffectRenderCommand>(
                currentSegment.segmentKey, currentSegment.effectAssignment.requestedEffectId));
            syncEffects = true;
        }

        if (effectChanged || effectParametersChanged)
        {
            commands.push_back(std::make_unique<SetSegmentEffectParametersRenderCommand>(
                currentSegment.segmentKey, currentSegment.effectAssignment.parameterValues));
            syncEffects = true;
        }
    }

    appendRuntimeSyncCommands(commands, syncPalettes, syncEffects);

    publishRenderCommands(renderCommandQueue_, std::move(commands));
}

bool RenderingManager::hasSegmentDefinition(const std::string_view segmentKey) const
{
    return std::any_of(segmentConfig_.segments.begin(), segmentConfig_.segments.end(),
                       [segmentKey](const SegmentDefinitionConfig& definition)
                       { return definition.key == segmentKey; });
}

bool RenderingManager::persistConfiguredState(const ConfiguredRenderStateStore& configuredState)
{
    return configurationManager_.write(RenderStateModuleName,
                                       buildRenderStateConfig(configuredState.segments(),
                                                              [this](const ConfiguredRenderSegmentState& segment)
                                                              { return toSegmentRenderStateConfig(segment); }));
}

bool RenderingManager::normalizeEffectAssignment(std::string effectId,
                                                 std::vector<RenderEffectParameterDto> effectParameters,
                                                 ConfiguredRenderEffectAssignment& normalizedAssignment) const
{
    normalizedAssignment.requestedEffectId = std::move(effectId);

    if (normalizedAssignment.requestedEffectId.empty() || effectManager_ == nullptr || !effectManager_->ready())
    {
        normalizedAssignment.parameterValues = std::move(effectParameters);
        return true;
    }

    const Render::EffectRegistration* registration = effectManager_->find(normalizedAssignment.requestedEffectId);
    if (registration == nullptr)
    {
        normalizedAssignment.parameterValues = std::move(effectParameters);
        return true;
    }

    normalizedAssignment.parameterValues.reserve(registration->parameters.size());

    for (const Render::EffectParameterDescriptor& descriptor : registration->parameters)
    {
        const auto suppliedIterator = std::find_if(effectParameters.begin(), effectParameters.end(),
                                                   [&descriptor](const RenderEffectParameterDto& parameter)
                                                   { return parameter.id == descriptor.id; });

        Render::EffectParameterValue normalizedValue = descriptor.initialValue;
        if (suppliedIterator != effectParameters.end())
        {
            if (!canonicalizeParameterValue(descriptor, suppliedIterator->value, normalizedValue))
            {
                return false;
            }
        }

        normalizedAssignment.parameterValues.push_back(
            RenderEffectParameterDto{descriptor.id, std::move(normalizedValue)});
    }

    for (const RenderEffectParameterDto& parameter : effectParameters)
    {
        const auto descriptorIterator = std::find_if(registration->parameters.begin(), registration->parameters.end(),
                                                     [&parameter](const Render::EffectParameterDescriptor& descriptor)
                                                     { return descriptor.id == parameter.id; });
        if (descriptorIterator == registration->parameters.end())
        {
            return false;
        }
    }

    return true;
}

bool RenderingManager::canonicalizeParameterValue(const Render::EffectParameterDescriptor& descriptor,
                                                  const Render::EffectParameterValue& value,
                                                  Render::EffectParameterValue& normalizedValue) const
{
    switch (descriptor.valueType)
    {
        case Render::EffectParameterValueType::Integer:
        {
            if (!std::holds_alternative<int32_t>(value))
            {
                return false;
            }

            const int32_t concreteValue = std::get<int32_t>(value);
            const int32_t minValue = std::holds_alternative<int32_t>(descriptor.minValue)
                                         ? std::get<int32_t>(descriptor.minValue)
                                         : static_cast<int32_t>(std::get<float>(descriptor.minValue));
            const int32_t maxValue = std::holds_alternative<int32_t>(descriptor.maxValue)
                                         ? std::get<int32_t>(descriptor.maxValue)
                                         : static_cast<int32_t>(std::get<float>(descriptor.maxValue));
            if (concreteValue < minValue || concreteValue > maxValue)
            {
                return false;
            }

            normalizedValue = concreteValue;
            return true;
        }

        case Render::EffectParameterValueType::Float:
        {
            if (!std::holds_alternative<float>(value))
            {
                return false;
            }

            const float concreteValue = std::get<float>(value);
            const float minValue = std::holds_alternative<float>(descriptor.minValue)
                                       ? std::get<float>(descriptor.minValue)
                                       : static_cast<float>(std::get<int32_t>(descriptor.minValue));
            const float maxValue = std::holds_alternative<float>(descriptor.maxValue)
                                       ? std::get<float>(descriptor.maxValue)
                                       : static_cast<float>(std::get<int32_t>(descriptor.maxValue));
            if (concreteValue < minValue || concreteValue > maxValue)
            {
                return false;
            }

            normalizedValue = concreteValue;
            return true;
        }

        case Render::EffectParameterValueType::Boolean:
            if (!std::holds_alternative<bool>(value))
            {
                return false;
            }

            normalizedValue = std::get<bool>(value);
            return true;

        case Render::EffectParameterValueType::Enum:
        {
            if (!std::holds_alternative<std::string>(value))
            {
                return false;
            }

            const std::string& concreteValue = std::get<std::string>(value);
            const auto optionIterator = std::find_if(descriptor.options.begin(), descriptor.options.end(),
                                                     [&concreteValue](const Render::EffectParameterOption& option)
                                                     { return option.id == concreteValue; });
            if (optionIterator == descriptor.options.end())
            {
                return false;
            }

            normalizedValue = concreteValue;
            return true;
        }

        case Render::EffectParameterValueType::Color:
        {
            if (!std::holds_alternative<std::string>(value))
            {
                return false;
            }

            const std::string& concreteValue = std::get<std::string>(value);
            if (!isHexColorString(concreteValue))
            {
                return false;
            }

            normalizedValue = concreteValue;
            return true;
        }
    }

    return false;
}

std::vector<std::string> RenderingManager::resolveSegmentMutationTargets(const std::string_view segmentKey) const
{
    std::vector<std::string> targets;
    const std::span<const ConfiguredRenderSegmentState> segments = configuredState_.segments();

    if (segmentKey == AllSegmentsWildcard)
    {
        targets.reserve(segments.size());
        for (const ConfiguredRenderSegmentState& segment : segments)
        {
            targets.push_back(segment.segmentKey);
        }

        return targets;
    }

    if (containsConfiguredSegment(segments, segmentKey))
    {
        targets.emplace_back(segmentKey);
    }

    return targets;
}

ConfiguredRenderSegmentState RenderingManager::toConfiguredRenderSegment(const SegmentRenderStateConfig& config) const
{
    ConfiguredRenderSegmentState segment;
    segment.segmentKey = config.segmentKey;
    segment.renderMode = config.renderMode;
    segment.paletteSource = config.paletteSource;

    std::vector<RenderEffectParameterDto> effectParameters;
    effectParameters.reserve(config.effectParameters.size());
    for (const RenderEffectParameterConfig& parameter : config.effectParameters)
    {
        effectParameters.push_back(RenderEffectParameterDto{parameter.id, parameter.value});
    }

    ConfiguredRenderEffectAssignment normalizedAssignment;
    if (!normalizeEffectAssignment(config.effectId, std::move(effectParameters), normalizedAssignment))
    {
        normalizedAssignment.requestedEffectId = config.effectId;
        normalizedAssignment.parameterValues.clear();
    }

    segment.effectAssignment = std::move(normalizedAssignment);

    std::vector<RenderEffectParameterDto> overlayParameters;
    overlayParameters.reserve(config.overlayParameters.size());
    for (const RenderEffectParameterConfig& parameter : config.overlayParameters)
    {
        overlayParameters.push_back(RenderEffectParameterDto{parameter.id, parameter.value});
    }

    ConfiguredRenderEffectAssignment normalizedOverlayAssignment;
    if (!normalizeEffectAssignment(config.overlayId, std::move(overlayParameters), normalizedOverlayAssignment))
    {
        normalizedOverlayAssignment.requestedEffectId = config.overlayId;
        normalizedOverlayAssignment.parameterValues.clear();
    }

    segment.overlayAssignment = std::move(normalizedOverlayAssignment);
    return segment;
}

SegmentRenderStateConfig RenderingManager::toSegmentRenderStateConfig(const ConfiguredRenderSegmentState& segment) const
{
    SegmentRenderStateConfig entry;
    entry.segmentKey = segment.segmentKey;
    entry.renderMode = segment.renderMode;
    entry.paletteSource = segment.paletteSource;
    entry.effectId = segment.effectAssignment.requestedEffectId;
    entry.effectParameters.reserve(segment.effectAssignment.parameterValues.size());

    for (const RenderEffectParameterDto& parameter : segment.effectAssignment.parameterValues)
    {
        entry.effectParameters.push_back(RenderEffectParameterConfig{parameter.id, parameter.value});
    }

    entry.overlayId = segment.overlayAssignment.requestedEffectId;
    entry.overlayParameters.reserve(segment.overlayAssignment.parameterValues.size());

    for (const RenderEffectParameterDto& parameter : segment.overlayAssignment.parameterValues)
    {
        entry.overlayParameters.push_back(RenderEffectParameterConfig{parameter.id, parameter.value});
    }

    return entry;
}

} // namespace PicoLED