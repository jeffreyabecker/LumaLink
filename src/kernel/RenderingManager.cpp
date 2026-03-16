#include "kernel/RenderingManager.h"

#include <algorithm>
#include <functional>
#include <utility>

#include "kernel/EffectManager.h"
#include "kernel/RenderingManagerSerialization.h"

namespace
{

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

[[nodiscard]] const PicoLED::OutputConfig* findOutputConfig(const PicoLED::OutputsConfig& outputsConfig,
                                                            const std::string_view outputKey)
{
    const auto iterator = std::find_if(outputsConfig.outputs.begin(), outputsConfig.outputs.end(),
                                       [outputKey](const PicoLED::OutputConfig& outputConfig)
                                       { return outputConfigKey(outputConfig) == outputKey; });

    if (iterator == outputsConfig.outputs.end())
    {
        return nullptr;
    }

    return &(*iterator);
}

[[nodiscard]] PicoLED::ConfiguredRenderEffectStage makeDisabledConfiguredRenderEffectStage()
{
    return PicoLED::makeConfiguredRenderEffectStage({}, {}, false);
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

    outputsConfig_ = RenderingManagerSerialization::readConfigDocument<OutputsConfig>(
        configurationManager_, RenderingManagerSerialization::Detail::OutputsDocumentKey);
    segmentConfig_ = RenderingManagerSerialization::readConfigDocument<SegmentConfig>(
        configurationManager_, RenderingManagerSerialization::Detail::SegmentDocumentKey);
    const RenderStateConfig persistedRenderState = RenderingManagerSerialization::readConfigDocument<RenderStateConfig>(
        configurationManager_, RenderingManagerSerialization::Detail::RenderStateDocumentKey);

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
        !RenderingManagerSerialization::writeConfigDocument(
            configurationManager_, RenderingManagerSerialization::Detail::RenderStateDocumentKey,
            normalizedRenderState))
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

bool RenderingManager::addOutput(OutputConfig outputConfig)
{
    if (!initialized_)
    {
        return false;
    }

    const std::string outputKey(outputConfigKey(outputConfig));
    if (outputKey.empty())
    {
        return false;
    }

    OutputsConfig nextOutputs = outputsConfig_;
    bool replaced = false;
    for (OutputConfig& existingOutput : nextOutputs.outputs)
    {
        if (outputConfigKey(existingOutput) == outputKey)
        {
            existingOutput = std::move(outputConfig);
            replaced = true;
            break;
        }
    }

    if (!replaced)
    {
        nextOutputs.outputs.push_back(std::move(outputConfig));
    }

    if (!RenderingManagerSerialization::writeConfigDocument(
            configurationManager_, RenderingManagerSerialization::Detail::OutputsDocumentKey, nextOutputs))
    {
        return false;
    }

    ConfiguredRenderStateStore nextConfiguredState = configuredState_;
    (void)nextConfiguredState.setTopologyGenerations(configuredState_.outputGeneration() + 1U,
                                                     configuredState_.mappingGeneration());

    outputsConfig_ = std::move(nextOutputs);
    configuredState_ = std::move(nextConfiguredState);

    if (renderCommandQueue_ != nullptr)
    {
        RenderCommandBatch commands;
        commands.push_back(std::make_unique<AddOutputRenderCommand>(*findOutputConfig(outputsConfig_, outputKey),
                                                                    configuredState_.outputGeneration(),
                                                                    configuredState_.mappingGeneration()));
        publishRenderCommands(renderCommandQueue_, std::move(commands));
    }

    return true;
}

bool RenderingManager::removeOutput(const std::string_view outputKey)
{
    if (!initialized_ || !hasOutputDefinition(outputKey))
    {
        return false;
    }

    OutputsConfig nextOutputs = outputsConfig_;
    std::erase_if(nextOutputs.outputs,
                  [outputKey](const OutputConfig& outputConfig) { return outputConfigKey(outputConfig) == outputKey; });

    SegmentConfig nextSegmentConfig = segmentConfig_;
    ConfiguredRenderStateStore nextConfiguredState = configuredState_;
    removeSegmentsMappedToOutput(outputKey, nextSegmentConfig, nextConfiguredState);

    const uint32_t nextMappingGeneration =
        configuredState_.mappingGeneration() +
        (nextSegmentConfig.segments.size() == segmentConfig_.segments.size() ? 0U : 1U);
    (void)nextConfiguredState.setTopologyGenerations(configuredState_.outputGeneration() + 1U, nextMappingGeneration);

    if (!RenderingManagerSerialization::writeConfigDocument(
            configurationManager_, RenderingManagerSerialization::Detail::OutputsDocumentKey, nextOutputs))
    {
        return false;
    }

    if (nextSegmentConfig.segments.size() != segmentConfig_.segments.size() &&
        !RenderingManagerSerialization::writeConfigDocument(
            configurationManager_, RenderingManagerSerialization::Detail::SegmentDocumentKey, nextSegmentConfig))
    {
        return false;
    }

    if (!persistConfiguredState(nextConfiguredState))
    {
        return false;
    }

    outputsConfig_ = std::move(nextOutputs);
    segmentConfig_ = std::move(nextSegmentConfig);
    configuredState_ = std::move(nextConfiguredState);

    if (renderCommandQueue_ != nullptr)
    {
        RenderCommandBatch commands;
        commands.push_back(std::make_unique<DeleteOutputRenderCommand>(
            std::string(outputKey), configuredState_.outputGeneration(), configuredState_.mappingGeneration()));
        publishRenderCommands(renderCommandQueue_, std::move(commands));
    }

    return true;
}

bool RenderingManager::addSegmentDefinition(SegmentDefinitionConfig segmentDefinition)
{
    if (!initialized_ || !segmentDefinitionReferencesKnownOutputs(segmentDefinition) || segmentDefinition.key.empty())
    {
        return false;
    }

    SegmentConfig nextSegmentConfig = segmentConfig_;
    bool replaced = false;
    for (SegmentDefinitionConfig& existingDefinition : nextSegmentConfig.segments)
    {
        if (existingDefinition.key == segmentDefinition.key)
        {
            existingDefinition = segmentDefinition;
            replaced = true;
            break;
        }
    }

    if (!replaced)
    {
        nextSegmentConfig.segments.push_back(segmentDefinition);
    }

    if (!RenderingManagerSerialization::writeConfigDocument(
            configurationManager_, RenderingManagerSerialization::Detail::SegmentDocumentKey, nextSegmentConfig))
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = configuredState_;
    if (!containsConfiguredSegment(candidate.segments(), segmentDefinition.key))
    {
        (void)candidate.upsertSegment(makeDefaultConfiguredRenderSegment(segmentDefinition.key));
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    segmentConfig_ = std::move(nextSegmentConfig);
    (void)candidate.setTopologyGenerations(configuredState_.outputGeneration(),
                                           configuredState_.mappingGeneration() + 1U);
    configuredState_ = std::move(candidate);

    if (renderCommandQueue_ != nullptr)
    {
        const ConfiguredRenderSegmentState* configuredSegment =
            findConfiguredSegment(configuredState_.segments(), segmentDefinition.key);
        if (configuredSegment != nullptr)
        {
            RenderCommandBatch commands;
            commands.push_back(std::make_unique<AddSegmentRenderCommand>(
                *configuredSegment, std::optional<SegmentDefinitionConfig>(std::move(segmentDefinition)),
                configuredState_.mappingGeneration()));
            publishRenderCommands(renderCommandQueue_, std::move(commands));
        }
    }

    return true;
}

bool RenderingManager::removeSegmentDefinition(const std::string_view segmentKey)
{
    if (!initialized_ || !hasSegmentDefinition(segmentKey))
    {
        return false;
    }

    SegmentConfig nextSegmentConfig = segmentConfig_;
    std::erase_if(nextSegmentConfig.segments,
                  [segmentKey](const SegmentDefinitionConfig& definition) { return definition.key == segmentKey; });

    if (!RenderingManagerSerialization::writeConfigDocument(
            configurationManager_, RenderingManagerSerialization::Detail::SegmentDocumentKey, nextSegmentConfig))
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.removeSegment(segmentKey))
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    segmentConfig_ = std::move(nextSegmentConfig);
    (void)candidate.setTopologyGenerations(configuredState_.outputGeneration(),
                                           configuredState_.mappingGeneration() + 1U);
    configuredState_ = std::move(candidate);

    if (renderCommandQueue_ != nullptr)
    {
        RenderCommandBatch commands;
        commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(std::string(segmentKey),
                                                                        configuredState_.mappingGeneration()));
        publishRenderCommands(renderCommandQueue_, std::move(commands));
    }

    return true;
}

bool RenderingManager::upsertSegmentState(const SegmentRenderStateConfig& segmentConfig)
{
    ConfiguredRenderSegmentState configuredSegment = toConfiguredRenderSegment(segmentConfig);
    if (configuredSegment.segmentKey.empty())
    {
        return false;
    }

    std::vector<ConfiguredRenderEffectStage> normalizedStages;
    if (!normalizeEffectStages(configuredSegment.effectStages, normalizedStages))
    {
        return false;
    }

    configuredSegment.effectStages = std::move(normalizedStages);
    return upsertSegment(std::move(configuredSegment));
}

bool RenderingManager::removeSegmentState(const std::string_view segmentKey)
{
    return removeSegment(segmentKey);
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

bool RenderingManager::setSegmentPalette(std::string_view segmentKey, std::string paletteSource,
                                         std::vector<RenderPaletteParameterDto> paletteParameters)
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
        changed = candidate.setSegmentPalette(target, paletteSource, paletteParameters) || changed;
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
    ConfiguredRenderEffectStage effectStage;
    effectStage.requestedEffectId = std::move(effectId);
    effectStage.parameterValues = std::move(effectParameters);
    effectStage.enabled = true;
    return setSegmentEffectStage(segmentKey, 0U, std::move(effectStage));
}

bool RenderingManager::setSegmentOverlay(std::string_view segmentKey, std::string overlayId,
                                         std::vector<RenderEffectParameterDto> overlayParameters)
{
    ConfiguredRenderEffectStage effectStage;
    effectStage.requestedEffectId = std::move(overlayId);
    effectStage.parameterValues = std::move(overlayParameters);
    effectStage.enabled = true;
    return setSegmentEffectStage(segmentKey, 1U, std::move(effectStage));
}

bool RenderingManager::setSegmentEffectStage(std::string_view segmentKey, const uint32_t stageIndex,
                                             ConfiguredRenderEffectStage effectStage)
{
    if (!initialized_)
    {
        return false;
    }

    ConfiguredRenderEffectStage normalizedStage;
    if (!normalizeEffectStage(std::move(effectStage.requestedEffectId), std::move(effectStage.parameterValues),
                              normalizedStage))
    {
        return false;
    }

    normalizedStage.enabled = effectStage.enabled;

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
        const ConfiguredRenderSegmentState* existingSegment = findConfiguredSegment(candidate.segments(), target);
        if (existingSegment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *existingSegment;
        while (updated.effectStages.size() <= stageIndex)
        {
            updated.effectStages.push_back(makeDisabledConfiguredRenderEffectStage());
        }
        updated.effectStages[stageIndex] = normalizedStage;

        std::vector<ConfiguredRenderEffectStage> normalizedStages;
        if (!normalizeEffectStages(updated.effectStages, normalizedStages))
        {
            return false;
        }

        updated.effectStages = std::move(normalizedStages);
        changed = candidate.upsertSegment(std::move(updated)) || changed;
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

bool RenderingManager::removeSegmentEffectStage(std::string_view segmentKey, const uint32_t stageIndex)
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
        const ConfiguredRenderSegmentState* existingSegment = findConfiguredSegment(candidate.segments(), target);
        if (existingSegment == nullptr || stageIndex >= existingSegment->effectStages.size())
        {
            continue;
        }

        ConfiguredRenderSegmentState updated = *existingSegment;
        updated.effectStages.erase(updated.effectStages.begin() + static_cast<std::ptrdiff_t>(stageIndex));

        std::vector<ConfiguredRenderEffectStage> normalizedStages;
        if (!normalizeEffectStages(updated.effectStages, normalizedStages))
        {
            return false;
        }

        updated.effectStages = std::move(normalizedStages);
        changed = candidate.upsertSegment(std::move(updated)) || changed;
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

bool RenderingManager::setSegmentEffectStages(std::string_view segmentKey,
                                              std::vector<ConfiguredRenderEffectStage> effectStages)
{
    if (!initialized_)
    {
        return false;
    }

    std::vector<ConfiguredRenderEffectStage> normalizedStages;
    if (!normalizeEffectStages(std::move(effectStages), normalizedStages))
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
        changed = candidate.setSegmentEffectStages(target, normalizedStages) || changed;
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

    if (!RenderingManagerSerialization::writeConfigDocument(
            configurationManager_, RenderingManagerSerialization::Detail::OutputsDocumentKey, outputsConfig))
    {
        return false;
    }

    if (nextSegmentConfig.segments.size() != segmentConfig_.segments.size() &&
        !RenderingManagerSerialization::writeConfigDocument(
            configurationManager_, RenderingManagerSerialization::Detail::SegmentDocumentKey, nextSegmentConfig))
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

    if (!RenderingManagerSerialization::writeConfigDocument(
            configurationManager_, RenderingManagerSerialization::Detail::SegmentDocumentKey, segmentConfig))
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

    publishRenderCommands(renderCommandQueue_, std::move(commands));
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
    commands.reserve(previousSegments.size() + (currentSegments.size() * 4U));

    for (const ConfiguredRenderSegmentState& previousSegment : previousSegments)
    {
        if (!containsConfiguredSegment(currentSegments, previousSegment.segmentKey))
        {
            commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(previousSegment.segmentKey,
                                                                            configuredState_.mappingGeneration()));
        }
    }

    for (const ConfiguredRenderSegmentState& currentSegment : currentSegments)
    {
        const ConfiguredRenderSegmentState* previousSegment =
            findConfiguredSegment(previousSegments, currentSegment.segmentKey);
        if (previousSegment == nullptr)
        {
            appendSegmentSnapshot(currentSegment, commands);
            continue;
        }

        const bool renderModeChanged = previousSegment->renderMode != currentSegment.renderMode;
        const bool paletteChanged = previousSegment->paletteSource != currentSegment.paletteSource;
        const bool paletteParametersChanged = previousSegment->paletteParameters != currentSegment.paletteParameters;
        const bool effectStagesChanged = previousSegment->effectStages != currentSegment.effectStages;
        const bool hasTopologyDefinition = hasSegmentDefinition(currentSegment.segmentKey);
        if (hasTopologyDefinition &&
            (renderModeChanged || paletteChanged || paletteParametersChanged || effectStagesChanged))
        {
            appendSegmentSnapshot(currentSegment, commands);
            continue;
        }

        if (renderModeChanged)
        {
            commands.push_back(std::make_unique<SetSegmentRenderModeRenderCommand>(currentSegment.segmentKey,
                                                                                   currentSegment.renderMode));
        }

        if (paletteChanged || paletteParametersChanged)
        {
            commands.push_back(std::make_unique<SetSegmentPaletteRenderCommand>(
                currentSegment.segmentKey, currentSegment.paletteSource, currentSegment.paletteParameters));
        }

        if (effectStagesChanged)
        {
            commands.push_back(std::make_unique<SetSegmentEffectStagesRenderCommand>(currentSegment.segmentKey,
                                                                                     currentSegment.effectStages));
        }
    }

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
    return RenderingManagerSerialization::writeConfigDocument(
        configurationManager_, RenderingManagerSerialization::Detail::RenderStateDocumentKey,
        buildRenderStateConfig(configuredState.segments(), [this](const ConfiguredRenderSegmentState& segment)
                               { return toSegmentRenderStateConfig(segment); }));
}

bool RenderingManager::normalizeEffectStage(std::string effectId,
                                            std::vector<RenderEffectParameterDto> effectParameters,
                                            ConfiguredRenderEffectStage& normalizedStage) const
{
    normalizedStage.requestedEffectId = std::move(effectId);
    normalizedStage.enabled = true;

    if (normalizedStage.requestedEffectId.empty() || effectManager_ == nullptr || !effectManager_->ready())
    {
        normalizedStage.parameterValues = std::move(effectParameters);
        return true;
    }

    const Render::EffectRegistration* registration = effectManager_->find(normalizedStage.requestedEffectId);
    if (registration == nullptr)
    {
        normalizedStage.parameterValues = std::move(effectParameters);
        return true;
    }

    normalizedStage.parameterValues.reserve(registration->parameters.size());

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

        normalizedStage.parameterValues.push_back(RenderEffectParameterDto{descriptor.id, std::move(normalizedValue)});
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

bool RenderingManager::normalizeEffectStages(std::vector<ConfiguredRenderEffectStage> effectStages,
                                             std::vector<ConfiguredRenderEffectStage>& normalizedStages) const
{
    normalizedStages.clear();
    normalizedStages.reserve(effectStages.size());

    bool foundEnabledSource = false;
    bool foundFilter = false;
    uint32_t stageIndex = 0;

    for (ConfiguredRenderEffectStage& effectStage : effectStages)
    {
        ConfiguredRenderEffectStage normalizedStage;
        normalizedStage.enabled = effectStage.enabled;

        if (!normalizeEffectStage(std::move(effectStage.requestedEffectId), std::move(effectStage.parameterValues),
                                  normalizedStage))
        {
            return false;
        }

        normalizedStage.enabled = effectStage.enabled;

        if (!normalizedStage.enabled)
        {
            normalizedStages.push_back(std::move(normalizedStage));
            continue;
        }

        Render::EffectStageKind stageKind =
            stageIndex == 0U ? Render::EffectStageKind::Source : Render::EffectStageKind::Filter;
        if (effectManager_ != nullptr && effectManager_->ready() && !normalizedStage.requestedEffectId.empty())
        {
            const Render::EffectRegistration* registration = effectManager_->find(normalizedStage.requestedEffectId);
            if (registration != nullptr)
            {
                stageKind = registration->stageKind;
            }
        }

        if (stageKind == Render::EffectStageKind::Source)
        {
            if (foundEnabledSource || foundFilter)
            {
                return false;
            }

            foundEnabledSource = true;
        }
        else
        {
            foundFilter = true;
            if (!foundEnabledSource)
            {
                return false;
            }
        }

        normalizedStages.push_back(std::move(normalizedStage));
        stageIndex += 1U;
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
    segment.paletteParameters.reserve(config.paletteParameters.size());
    for (const RenderPaletteParameterConfig& parameter : config.paletteParameters)
    {
        segment.paletteParameters.push_back(RenderPaletteParameterDto{parameter.id, parameter.value});
    }

    segment.effectStages.reserve(config.effectStages.size());
    for (const RenderEffectStageConfig& effectStageConfig : config.effectStages)
    {
        std::vector<RenderEffectParameterDto> effectParameters;
        effectParameters.reserve(effectStageConfig.parameters.size());
        for (const RenderEffectParameterConfig& parameter : effectStageConfig.parameters)
        {
            effectParameters.push_back(RenderEffectParameterDto{parameter.id, parameter.value});
        }

        ConfiguredRenderEffectStage normalizedStage;
        normalizedStage.enabled = effectStageConfig.enabled;
        if (!normalizeEffectStage(effectStageConfig.effectId, std::move(effectParameters), normalizedStage))
        {
            normalizedStage.requestedEffectId = effectStageConfig.effectId;
            normalizedStage.parameterValues.clear();
            normalizedStage.enabled = effectStageConfig.enabled;
        }

        segment.effectStages.push_back(std::move(normalizedStage));
    }

    return segment;
}

SegmentRenderStateConfig RenderingManager::toSegmentRenderStateConfig(const ConfiguredRenderSegmentState& segment) const
{
    SegmentRenderStateConfig entry;
    entry.segmentKey = segment.segmentKey;
    entry.renderMode = segment.renderMode;
    entry.paletteSource = segment.paletteSource;
    entry.paletteParameters.reserve(segment.paletteParameters.size());
    for (const RenderPaletteParameterDto& parameter : segment.paletteParameters)
    {
        entry.paletteParameters.push_back(RenderPaletteParameterConfig{parameter.id, parameter.value});
    }
    entry.effectStages.reserve(segment.effectStages.size());
    for (const ConfiguredRenderEffectStage& effectStage : segment.effectStages)
    {
        RenderEffectStageConfig stageConfig;
        stageConfig.effectId = effectStage.requestedEffectId;
        stageConfig.enabled = effectStage.enabled;
        stageConfig.parameters.reserve(effectStage.parameterValues.size());
        for (const RenderEffectParameterDto& parameter : effectStage.parameterValues)
        {
            stageConfig.parameters.push_back(RenderEffectParameterConfig{parameter.id, parameter.value});
        }

        entry.effectStages.push_back(std::move(stageConfig));
    }

    return entry;
}

} // namespace PicoLED