#include "kernel/RenderingManager.h"

#include <algorithm>
#include <functional>
#include <iterator>
#include <utility>

#include "config/RenderingConfigs.h"
#include "render/ConfiguredRenderSegmentStateDiff.h"
#include "render/OutputFactory.h"

namespace
{

constexpr std::string_view OutputsDocumentKey = "rendering/outputs.msgpack";
constexpr std::string_view SegmentDocumentKey = "rendering/segments.msgpack";
constexpr std::string_view RenderStateDocumentKey = "rendering/render-state.msgpack";

 inline lumalink::OutputsConfig readOutputsConfigDocument(
    lumalink::ConfigurationManager& configurationManager,
    const lumalink::OutputsConfig& defaultValue = lumalink::OutputsConfig{})
{
    return configurationManager
        .readDocumentModel<lumalink::OutputsConfig, lumalink::OutputsConfigDocumentSpec>(OutputsDocumentKey)
        .value_or(defaultValue);
}

 inline bool writeOutputsConfigDocument(lumalink::ConfigurationManager& configurationManager,
                                                     const lumalink::OutputsConfig& config)
{
    return configurationManager.writeDocumentModel<lumalink::OutputsConfig, lumalink::OutputsConfigDocumentSpec>(
    OutputsDocumentKey, config);
}

 inline lumalink::SegmentConfig readSegmentConfigDocument(
    lumalink::ConfigurationManager& configurationManager,
    const lumalink::SegmentConfig& defaultValue = lumalink::SegmentConfig{})
{
    return configurationManager
        .readDocumentModel<lumalink::SegmentConfig, lumalink::SegmentConfigDocumentSpec>(SegmentDocumentKey)
        .value_or(defaultValue);
}

 inline bool writeSegmentConfigDocument(lumalink::ConfigurationManager& configurationManager,
                                                     const lumalink::SegmentConfig& config)
{
    return configurationManager.writeDocumentModel<lumalink::SegmentConfig, lumalink::SegmentConfigDocumentSpec>(
    SegmentDocumentKey, config);
}

 inline lumalink::RenderStateConfig readRenderStateConfigDocument(
    lumalink::ConfigurationManager& configurationManager,
    const lumalink::RenderStateConfig& defaultValue = lumalink::RenderStateConfig{})
{
    return configurationManager
        .readDocumentModel<lumalink::RenderStateConfig, lumalink::RenderStateConfigDocumentSpec>(RenderStateDocumentKey)
        .value_or(defaultValue);
}

 inline bool writeRenderStateConfigDocument(lumalink::ConfigurationManager& configurationManager,
                                                         const lumalink::RenderStateConfig& config)
{
    return configurationManager.writeDocumentModel<lumalink::RenderStateConfig,
                                                   lumalink::RenderStateConfigDocumentSpec>(
    RenderStateDocumentKey, config);
}

 lumalink::ConfiguredRenderSegmentState
makeDefaultConfiguredRenderSegment(const std::string_view segmentKey)
{
    lumalink::ConfiguredRenderSegmentState segment;
    segment.segmentKey = segmentKey;
    return segment;
}

 lumalink::ConfiguredRenderSegmentState
makeDisabledConfiguredRenderSegment(const std::string_view segmentKey)
{
    lumalink::ConfiguredRenderSegmentState segment = makeDefaultConfiguredRenderSegment(segmentKey);
    segment.enabled = false;
    return segment;
}

 lumalink::RenderStateConfig buildRenderStateConfig(
    const std::span<const lumalink::ConfiguredRenderSegmentState> segments,
    const std::function<lumalink::SegmentRenderStateConfig(const lumalink::ConfiguredRenderSegmentState&)>&
        convertSegment)
{
    lumalink::RenderStateConfig config;
    config.segments.reserve(segments.size());

    for (const lumalink::ConfiguredRenderSegmentState& segment : segments)
    {
        config.segments.push_back(convertSegment(segment));
    }

    return config;
}

 bool containsConfiguredSegment(const std::span<const lumalink::ConfiguredRenderSegmentState> segments,
                                             const std::string_view segmentKey)
{
    return std::any_of(segments.begin(), segments.end(),
                       [segmentKey](const lumalink::ConfiguredRenderSegmentState& segment)
                       { return segment.segmentKey == segmentKey; });
}

 const lumalink::ConfiguredRenderSegmentState*
findConfiguredSegment(const std::span<const lumalink::ConfiguredRenderSegmentState> segments,
                      const std::string_view segmentKey)
{
    const auto iterator = std::find_if(segments.begin(), segments.end(),
                                       [segmentKey](const lumalink::ConfiguredRenderSegmentState& segment)
                                       { return segment.segmentKey == segmentKey; });

    if (iterator == segments.end())
    {
        return nullptr;
    }

    return &(*iterator);
}

 const lumalink::SegmentDefinitionConfig*
findSegmentDefinition(const std::span<const lumalink::SegmentDefinitionConfig> segments,
                      const std::string_view segmentKey)
{
    const auto iterator =
        std::find_if(segments.begin(), segments.end(), [segmentKey](const lumalink::SegmentDefinitionConfig& definition)
                     { return definition.key == segmentKey; });

    if (iterator == segments.end())
    {
        return nullptr;
    }

    return &(*iterator);
}

 uint32_t outputPhysicalLength(const lumalink::OutputDefinition& output)
{
    return lumalink::outputLength(output);
}

 lumalink::SegmentDefinitionConfig
makeOutputBackedSegmentDefinition(const lumalink::OutputDefinition& output)
{
    lumalink::SegmentDefinitionConfig definition;
    definition.key = std::string(lumalink::outputKey(output));
    const std::string_view title = lumalink::outputTitle(output);
    definition.title = title.empty() ? definition.key : std::string(title);
    definition.curated = true;
    definition.runs.push_back(lumalink::SegmentRunConfig{
        .outputKey = definition.key,
        .physicalStart = 0,
        .physicalLength = outputPhysicalLength(output),
    });
    return definition;
}

 bool isHexColorString(const std::string& value)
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

lumalink::RenderStateChange determineConfiguredSegmentChange(const lumalink::ConfiguredRenderSegmentState& current,
                                                             const lumalink::ConfiguredRenderSegmentState& updated)
{
    lumalink::RenderStateChange changeMask = lumalink::RenderStateChange::None;

    if (current.enabled != updated.enabled)
    {
        changeMask |= lumalink::RenderStateChange::SegmentEnabled;
    }

    if (current.renderMode != updated.renderMode)
    {
        changeMask |= lumalink::RenderStateChange::RenderMode;
    }

    if (current.paletteSource != updated.paletteSource)
    {
        changeMask |= lumalink::RenderStateChange::PaletteSelection;
    }

    if (current.paletteParameters != updated.paletteParameters)
    {
        changeMask |= lumalink::RenderStateChange::PaletteParameters;
    }

    if (current.effectStages != updated.effectStages)
    {
        changeMask |= lumalink::RenderStateChange::EffectStages;
    }

    return changeMask;
}

void commitConfiguredStateMutation(uint32_t& configuredSegmentVersion)
{
    configuredSegmentVersion += 1U;
}

bool upsertConfiguredSegment(std::vector<lumalink::ConfiguredRenderSegmentState>& segments,
                            lumalink::ConfiguredRenderSegmentState segment,
                            uint32_t& configuredSegmentVersion)
{
    if (segment.segmentKey.empty())
    {
        return false;
    }

    const auto iterator = std::find_if(segments.begin(), segments.end(),
                                       [&segment](const lumalink::ConfiguredRenderSegmentState& existingSegment)
                                       { return existingSegment.segmentKey == segment.segmentKey; });
    if (iterator == segments.end())
    {
        segments.push_back(std::move(segment));
        commitConfiguredStateMutation(configuredSegmentVersion);
        return true;
    }

    const lumalink::RenderStateChange changeMask = determineConfiguredSegmentChange(*iterator, segment);
    if (changeMask == lumalink::RenderStateChange::None)
    {
        return false;
    }

    iterator->renderMode = segment.renderMode;
    iterator->enabled = segment.enabled;
    iterator->paletteSource = std::move(segment.paletteSource);
    iterator->paletteParameters = std::move(segment.paletteParameters);
    iterator->effectStages = std::move(segment.effectStages);
    commitConfiguredStateMutation(configuredSegmentVersion);
    return true;
}

bool removeConfiguredSegment(std::vector<lumalink::ConfiguredRenderSegmentState>& segments,
                             std::string_view segmentKey,
                             uint32_t& configuredSegmentVersion)
{
    const auto iterator = std::find_if(segments.begin(), segments.end(),
                                       [segmentKey](const lumalink::ConfiguredRenderSegmentState& segment)
                                       { return segment.segmentKey == segmentKey; });
    if (iterator == segments.end())
    {
        return false;
    }

    segments.erase(iterator);
    commitConfiguredStateMutation(configuredSegmentVersion);
    return true;
}

bool setTopologyGenerations(const uint32_t nextOutputVersion,
                            uint32_t& outputVersion,
                            const uint32_t nextSegmentDefinitionVersion,
                            uint32_t& segmentDefinitionVersion,
                            uint32_t& configuredSegmentVersion)
{
    bool changed = false;

    if (outputVersion != nextOutputVersion)
    {
        outputVersion = nextOutputVersion;
        changed = true;
    }

    if (segmentDefinitionVersion != nextSegmentDefinitionVersion)
    {
        segmentDefinitionVersion = nextSegmentDefinitionVersion;
        changed = true;
    }

    if (changed)
    {
        commitConfiguredStateMutation(configuredSegmentVersion);
    }

    return changed;
}

void publishRenderCommands(lumalink::IRenderCommandQueue* renderCommandQueue,
                           lumalink::RenderCommandBatch&& commandBatch)
{
    if (renderCommandQueue == nullptr || commandBatch.empty())
    {
        return;
    }

    (void)renderCommandQueue->enqueue(std::move(commandBatch));
}

} // namespace

namespace lumalink
{

RenderingManager::RenderingManager(ConfigurationManager& configurationManager)
    : configurationManager_(configurationManager)
{
}

void RenderingManager::bindEffectManager(const IFindEffectRegistrations& effectManager)
{
    effectManager_ = &effectManager;
}

void RenderingManager::bindOutputFactory(const OutputFactory& outputFactory)
{
    outputFactory_ = &outputFactory;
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

    outputsConfig_ = readOutputsConfigDocument(configurationManager_);
    if (outputFactory_ == nullptr && !outputsConfig_.outputs.empty())
    {
        return false;
    }

    segmentConfig_ = readSegmentConfigDocument(configurationManager_);
    const RenderStateConfig persistedRenderState = readRenderStateConfigDocument(configurationManager_);

    std::vector<ConfiguredRenderSegmentState> candidateSegments;
    uint32_t candidateConfiguredSegmentVersion = 0;
    if (!segmentConfig_.segments.empty())
    {
        for (const SegmentRenderStateConfig& persistedSegment : persistedRenderState.segments)
        {
            if (hasSegmentDefinition(persistedSegment.segmentKey))
            {
                (void)upsertConfiguredSegment(candidateSegments, toConfiguredRenderSegment(persistedSegment),
                                             candidateConfiguredSegmentVersion);
            }
        }
    }
    else
    {
        for (const SegmentRenderStateConfig& persistedSegment : persistedRenderState.segments)
        {
            (void)upsertConfiguredSegment(candidateSegments, toConfiguredRenderSegment(persistedSegment),
                                         candidateConfiguredSegmentVersion);
        }
    }

    const RenderStateConfig normalizedRenderState =
        buildRenderStateConfig(candidateSegments, [this](const ConfiguredRenderSegmentState& segment)
                               { return toSegmentRenderStateConfig(segment); });
    if (!(normalizedRenderState == persistedRenderState) &&
        !writeRenderStateConfigDocument(configurationManager_, normalizedRenderState))
    {
        return false;
    }

    configuredSegments_ = std::move(candidateSegments);
    configuredSegmentVersion_ = candidateConfiguredSegmentVersion;
    initialized_ = true;
    publishFullState();
    return initialized_;
}

bool RenderingManager::ready() const
{
    return initialized_;
}

bool RenderingManager::addOutput(OutputDefinition outputConfig)
{
    if (!initialized_)
    {
        return false;
    }

    if (outputFactory_ == nullptr)
    {
        return false;
    }

    const std::string outputKey(outputConfig.key);
    if (outputKey.empty())
    {
        return false;
    }

    const SegmentDefinitionConfig autoSegmentDefinition = makeOutputBackedSegmentDefinition(outputConfig);

    OutputsConfig nextOutputs = outputsConfig_;
    bool replaced = false;
    for (OutputDefinition& existingOutput : nextOutputs.outputs)
    {
        if (lumalink::outputKey(existingOutput) == outputKey)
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

    if (!writeOutputsConfigDocument(configurationManager_, nextOutputs))
    {
        return false;
    }

    SegmentConfig nextSegmentConfig = segmentConfig_;
    bool createdSegmentDefinition = false;
    if (!replaced && !hasSegmentDefinition(outputKey))
    {
        nextSegmentConfig.segments.push_back(autoSegmentDefinition);
        createdSegmentDefinition = true;
    }

    std::vector<ConfiguredRenderSegmentState> nextConfiguredSegments = configuredSegments_;
    uint32_t nextConfiguredSegmentVersion = configuredSegmentVersion_;
    uint32_t nextOutputVersion = outputVersion_;
    uint32_t nextSegmentDefinitionVersion = segmentDefinitionVersion_;
    bool createdSegmentState = false;
    if (!replaced && !containsConfiguredSegment(nextConfiguredSegments, outputKey))
    {
        createdSegmentState = upsertConfiguredSegment(nextConfiguredSegments, makeDisabledConfiguredRenderSegment(outputKey),
                                                     nextConfiguredSegmentVersion);
    }

    const uint32_t nextMappingGeneration =
        segmentDefinitionVersion_ + ((createdSegmentDefinition || createdSegmentState) ? 1U : 0U);
    (void)setTopologyGenerations(outputVersion_ + 1U, nextOutputVersion, nextMappingGeneration,
                                 nextSegmentDefinitionVersion, nextConfiguredSegmentVersion);

    if (createdSegmentDefinition &&
        !writeSegmentConfigDocument(configurationManager_, nextSegmentConfig))
    {
        return false;
    }

    if ((createdSegmentState || nextOutputVersion != outputVersion_) &&
        !persistConfiguredState(nextConfiguredSegments))
    {
        return false;
    }

    outputsConfig_ = std::move(nextOutputs);
    segmentConfig_ = std::move(nextSegmentConfig);
    configuredSegments_ = std::move(nextConfiguredSegments);
    configuredSegmentVersion_ = nextConfiguredSegmentVersion;
    outputVersion_ = nextOutputVersion;
    segmentDefinitionVersion_ = nextSegmentDefinitionVersion;

    if (renderCommandQueue_ != nullptr)
    {
        RenderCommandBatch commands;
        const auto outputIterator = std::find_if(outputsConfig_.outputs.begin(), outputsConfig_.outputs.end(),
                                                 [&outputKey](const OutputDefinition& config)
                                                 { return lumalink::outputKey(config) == outputKey; });
        if (outputIterator == outputsConfig_.outputs.end())
        {
            return false;
        }

        JsonDocument outputDocument;
        const auto encoded = lumalink::json::serialize<OutputDefinitionSpec>(*outputIterator, outputDocument);
        if (!encoded.has_value())
        {
            return false;
        }

        commands.push_back(std::make_unique<AddOutputRenderCommand>(std::string(outputKey), std::move(outputDocument)));

        const ConfiguredRenderSegmentState* configuredSegment = findConfiguredSegment(configuredSegments_, outputKey);
        if (configuredSegment != nullptr && hasSegmentDefinition(outputKey))
        {
            appendSegmentSnapshot(*configuredSegment, commands);
        }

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
    std::erase_if(nextOutputs.outputs, [outputKey](const OutputDefinition& outputConfig)
                  { return lumalink::outputKey(outputConfig) == outputKey; });

    SegmentConfig nextSegmentConfig = segmentConfig_;
    std::vector<ConfiguredRenderSegmentState> nextConfiguredSegments = configuredSegments_;
    uint32_t nextConfiguredSegmentVersion = configuredSegmentVersion_;
    uint32_t nextOutputVersion = outputVersion_;
    uint32_t nextSegmentDefinitionVersion = segmentDefinitionVersion_;
    removeSegmentsMappedToOutput(outputKey, nextSegmentConfig, nextConfiguredSegments, nextConfiguredSegmentVersion);

    const uint32_t nextMappingGeneration =
        segmentDefinitionVersion_ +
        (nextSegmentConfig.segments.size() == segmentConfig_.segments.size() ? 0U : 1U);
    (void)setTopologyGenerations(outputVersion_ + 1U, nextOutputVersion, nextMappingGeneration,
                                 nextSegmentDefinitionVersion, nextConfiguredSegmentVersion);

    if (!writeOutputsConfigDocument(configurationManager_, nextOutputs))
    {
        return false;
    }

    if (nextSegmentConfig.segments.size() != segmentConfig_.segments.size() &&
        !writeSegmentConfigDocument(configurationManager_, nextSegmentConfig))
    {
        return false;
    }

    if (!persistConfiguredState(nextConfiguredSegments))
    {
        return false;
    }

    outputsConfig_ = std::move(nextOutputs);
    segmentConfig_ = std::move(nextSegmentConfig);
    configuredSegments_ = std::move(nextConfiguredSegments);
    configuredSegmentVersion_ = nextConfiguredSegmentVersion;
    outputVersion_ = nextOutputVersion;
    segmentDefinitionVersion_ = nextSegmentDefinitionVersion;

    if (renderCommandQueue_ != nullptr)
    {
        RenderCommandBatch commands;
        commands.push_back(std::make_unique<DeleteOutputRenderCommand>(std::string(outputKey)));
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
    std::optional<SegmentDefinitionConfig> previousDefinition;
    for (SegmentDefinitionConfig& existingDefinition : nextSegmentConfig.segments)
    {
        if (existingDefinition.key == segmentDefinition.key)
        {
            previousDefinition = existingDefinition;
            existingDefinition = segmentDefinition;
            replaced = true;
            break;
        }
    }

    if (!replaced)
    {
        nextSegmentConfig.segments.push_back(segmentDefinition);
    }

    if (!writeSegmentConfigDocument(configurationManager_, nextSegmentConfig))
    {
        return false;
    }

    segmentConfig_ = std::move(nextSegmentConfig);
    uint32_t nextConfiguredSegmentVersion = configuredSegmentVersion_;
    uint32_t nextOutputVersion = outputVersion_;
    uint32_t nextSegmentDefinitionVersion = segmentDefinitionVersion_;
    (void)setTopologyGenerations(outputVersion_, nextOutputVersion, segmentDefinitionVersion_ + 1U,
                                 nextSegmentDefinitionVersion, nextConfiguredSegmentVersion);
    configuredSegmentVersion_ = nextConfiguredSegmentVersion;
    outputVersion_ = nextOutputVersion;
    segmentDefinitionVersion_ = nextSegmentDefinitionVersion;

    if (renderCommandQueue_ != nullptr)
    {
        RenderCommandBatch commands;
        const bool wasCurated = previousDefinition.has_value() && previousDefinition->curated;
        if (wasCurated && !segmentDefinition.curated)
        {
            commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(segmentDefinition.key));
        }
        else if (segmentDefinition.curated)
        {
            const ConfiguredRenderSegmentState* configuredSegment =
                findConfiguredSegment(configuredSegments_, segmentDefinition.key);
            const ConfiguredRenderSegmentState runtimeSegment =
                configuredSegment != nullptr ? *configuredSegment
                                             : makeDisabledConfiguredRenderSegment(segmentDefinition.key);

            commands.push_back(std::make_unique<AddSegmentRenderCommand>(
                runtimeSegment, std::optional<SegmentDefinitionConfig>(std::move(segmentDefinition))));
        }

        if (!commands.empty())
        {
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

    if (!writeSegmentConfigDocument(configurationManager_, nextSegmentConfig))
    {
        return false;
    }

    std::vector<ConfiguredRenderSegmentState> candidateSegments = configuredSegments_;
    uint32_t candidateConfiguredSegmentVersion = configuredSegmentVersion_;
    uint32_t nextOutputVersion = outputVersion_;
    uint32_t nextSegmentDefinitionVersion = segmentDefinitionVersion_;
    const bool removedConfiguredSegment =
        removeConfiguredSegment(candidateSegments, segmentKey, candidateConfiguredSegmentVersion);
    if (removedConfiguredSegment && !persistConfiguredState(candidateSegments))
    {
        return false;
    }

    segmentConfig_ = std::move(nextSegmentConfig);
    (void)setTopologyGenerations(outputVersion_, nextOutputVersion, segmentDefinitionVersion_ + 1U,
                                 nextSegmentDefinitionVersion, candidateConfiguredSegmentVersion);
    configuredSegments_ = std::move(candidateSegments);
    configuredSegmentVersion_ = candidateConfiguredSegmentVersion;
    outputVersion_ = nextOutputVersion;
    segmentDefinitionVersion_ = nextSegmentDefinitionVersion;

    if (renderCommandQueue_ != nullptr)
    {
        RenderCommandBatch commands;
        commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(std::string(segmentKey)));
        publishRenderCommands(renderCommandQueue_, std::move(commands));
    }

    return true;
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

    const std::string segmentKey = segment.segmentKey;
    std::optional<ConfiguredRenderSegmentState> previousSegment;
    if (const ConfiguredRenderSegmentState* existingSegment =
            findConfiguredSegment(configuredSegments_, segmentKey);
        existingSegment != nullptr)
    {
        previousSegment = *existingSegment;
    }

    std::vector<ConfiguredRenderSegmentState> candidateSegments = configuredSegments_;
    uint32_t candidateConfiguredSegmentVersion = configuredSegmentVersion_;
    if (!upsertConfiguredSegment(candidateSegments, std::move(segment), candidateConfiguredSegmentVersion))
    {
        return false;
    }

    const ConfiguredRenderSegmentState* updatedSegment = findConfiguredSegment(candidateSegments, segmentKey);
    if (updatedSegment == nullptr)
    {
        return false;
    }

    const ConfiguredRenderSegmentState currentSegment = *updatedSegment;

    if (!persistConfiguredState(candidateSegments))
    {
        return false;
    }

    configuredSegments_ = std::move(candidateSegments);
    configuredSegmentVersion_ = candidateConfiguredSegmentVersion;
    publishConfiguredSegmentChange(previousSegment.has_value() ? &(*previousSegment) : nullptr, &currentSegment);
    return true;
}

bool RenderingManager::removeSegment(std::string_view segmentKey)
{
    if (!initialized_)
    {
        return false;
    }

    std::optional<ConfiguredRenderSegmentState> previousSegment;
    if (const ConfiguredRenderSegmentState* existingSegment =
            findConfiguredSegment(configuredSegments_, segmentKey);
        existingSegment != nullptr)
    {
        previousSegment = *existingSegment;
    }

    std::vector<ConfiguredRenderSegmentState> candidateSegments = configuredSegments_;
    uint32_t candidateConfiguredSegmentVersion = configuredSegmentVersion_;
    if (!removeConfiguredSegment(candidateSegments, segmentKey, candidateConfiguredSegmentVersion))
    {
        return false;
    }

    if (!persistConfiguredState(candidateSegments))
    {
        return false;
    }

    configuredSegments_ = std::move(candidateSegments);
    configuredSegmentVersion_ = candidateConfiguredSegmentVersion;
    publishConfiguredSegmentChange(previousSegment.has_value() ? &(*previousSegment) : nullptr, nullptr);
    return true;
}

bool RenderingManager::setGlobalLightEnabled(const bool enabled)
{
    if (!initialized_)
    {
        return false;
    }

    if (globalLightEnabled_ == enabled)
    {
        return true;
    }

    globalLightEnabled_ = enabled;
    ++globalLightStateVersion_;

    if (renderCommandQueue_ != nullptr)
    {
        RenderCommandBatch commands;
        commands.push_back(std::make_unique<SetGlobalLightStateRenderCommand>(globalLightEnabled_));
        publishRenderCommands(renderCommandQueue_, std::move(commands));
    }

    return true;
}

bool RenderingManager::setGlobalBrightness(const lw::Color::ComponentType brightness)
{
    if (!initialized_)
    {
        return false;
    }

    if (globalBrightness_ == brightness)
    {
        return true;
    }

    globalBrightness_ = brightness;
    ++globalLightStateVersion_;

    if (renderCommandQueue_ != nullptr)
    {
        RenderCommandBatch commands;
        commands.push_back(std::make_unique<SetGlobalBrightnessRenderCommand>(globalBrightness_));
        publishRenderCommands(renderCommandQueue_, std::move(commands));
    }

    return true;
}

bool RenderingManager::hasOutputDefinition(const std::string_view outputKey) const
{
    return std::any_of(outputsConfig_.outputs.begin(), outputsConfig_.outputs.end(),
                       [outputKey](const OutputDefinition& outputConfig)
                       { return lumalink::outputKey(outputConfig) == outputKey; });
}

bool RenderingManager::segmentDefinitionReferencesKnownOutputs(const SegmentDefinitionConfig& definition) const
{
    return std::all_of(definition.runs.begin(), definition.runs.end(), [this](const SegmentRunConfig& run)
                       { return !run.outputKey.empty() && hasOutputDefinition(run.outputKey); });
}

bool RenderingManager::shouldPublishRuntimeSegment(const std::string_view segmentKey) const
{
    if (segmentConfig_.segments.empty())
    {
        return true;
    }

    const SegmentDefinitionConfig* definition = findSegmentDefinition(segmentConfig_.segments, segmentKey);
    return definition != nullptr && definition->curated;
}

void RenderingManager::removeSegmentsMappedToOutput(std::string_view outputKey, SegmentConfig& segmentConfig,
                                                    std::vector<ConfiguredRenderSegmentState>& configuredSegments,
                                                    uint32_t& configuredSegmentVersion) const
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
        (void)removeConfiguredSegment(configuredSegments, segmentKey, configuredSegmentVersion);
    }
}

void RenderingManager::publishFullState()
{
    if (renderCommandQueue_ == nullptr)
    {
        return;
    }

    const std::span<const ConfiguredRenderSegmentState> segments = configuredSegments_;
    RenderCommandBatch commands;
    commands.reserve(outputsConfig_.outputs.size() + segments.size() + 4U);

    for (const OutputDefinition& outputConfig : outputsConfig_.outputs)
    {
        JsonDocument outputDocument;
        const auto encoded = lumalink::json::serialize<OutputDefinitionSpec>(outputConfig, outputDocument);
        if (!encoded.has_value())
        {
            return;
        }

        commands.push_back(std::make_unique<AddOutputRenderCommand>(std::string(lumalink::outputKey(outputConfig)),
                                                                    std::move(outputDocument)));
    }

    commands.push_back(std::make_unique<SetGlobalLightStateRenderCommand>(globalLightEnabled_));
    commands.push_back(std::make_unique<SetGlobalBrightnessRenderCommand>(globalBrightness_));

    if (segmentConfig_.segments.empty())
    {
        for (const ConfiguredRenderSegmentState& configuredSegment : segments)
        {
            commands.push_back(std::make_unique<AddSegmentRenderCommand>(configuredSegment, std::nullopt));
        }

        publishRenderCommands(renderCommandQueue_, std::move(commands));
        return;
    }

    for (const SegmentDefinitionConfig& definition : segmentConfig_.segments)
    {
        if (!definition.curated)
        {
            continue;
        }

        const ConfiguredRenderSegmentState* configuredSegment = findConfiguredSegment(segments, definition.key);
        const ConfiguredRenderSegmentState runtimeSegment =
            configuredSegment != nullptr ? *configuredSegment : makeDisabledConfiguredRenderSegment(definition.key);

        commands.push_back(std::make_unique<AddSegmentRenderCommand>(
            runtimeSegment, std::optional<SegmentDefinitionConfig>(definition)));
    }

    publishRenderCommands(renderCommandQueue_, std::move(commands));
}

void RenderingManager::appendSegmentSnapshot(const ConfiguredRenderSegmentState& segment,
                                             RenderCommandBatch& commands) const
{
    std::optional<SegmentDefinitionConfig> definition;
    const SegmentDefinitionConfig* iterator = findSegmentDefinition(segmentConfig_.segments, segment.segmentKey);
    if (iterator != nullptr)
    {
        definition = *iterator;
    }

    commands.push_back(std::make_unique<AddSegmentRenderCommand>(segment, std::move(definition)));
}

void RenderingManager::publishConfiguredSegmentChange(const ConfiguredRenderSegmentState* previousSegment,
                                                      const ConfiguredRenderSegmentState* currentSegment)
{
    if (renderCommandQueue_ == nullptr)
    {
        return;
    }

    if (previousSegment == nullptr && currentSegment == nullptr)
    {
        return;
    }

    const std::string_view segmentKey =
        currentSegment != nullptr ? std::string_view(currentSegment->segmentKey) : std::string_view(previousSegment->segmentKey);
    if (!shouldPublishRuntimeSegment(segmentKey))
    {
        return;
    }

    RenderCommandBatch commands;
    commands.reserve(9U);

    if (previousSegment == nullptr)
    {
        appendSegmentSnapshot(*currentSegment, commands);
        publishRenderCommands(renderCommandQueue_, std::move(commands));
        return;
    }

    if (currentSegment == nullptr)
    {
        commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(previousSegment->segmentKey));
        publishRenderCommands(renderCommandQueue_, std::move(commands));
        return;
    }

    if (*previousSegment == *currentSegment)
    {
        return;
    }

    if (hasSegmentDefinition(currentSegment->segmentKey))
    {
        appendSegmentSnapshot(*currentSegment, commands);
        publishRenderCommands(renderCommandQueue_, std::move(commands));
        return;
    }

    commands = ConfiguredRenderSegmentStateDiff::diff(*previousSegment, *currentSegment);

    publishRenderCommands(renderCommandQueue_, std::move(commands));
}

bool RenderingManager::hasSegmentDefinition(const std::string_view segmentKey) const
{
    return std::any_of(segmentConfig_.segments.begin(), segmentConfig_.segments.end(),
                       [segmentKey](const SegmentDefinitionConfig& definition)
                       { return definition.key == segmentKey; });
}

bool RenderingManager::persistConfiguredState(const std::span<const ConfiguredRenderSegmentState> configuredSegments)
{
    return writeRenderStateConfigDocument(
        configurationManager_,
        buildRenderStateConfig(configuredSegments, [this](const ConfiguredRenderSegmentState& segment)
                               { return toSegmentRenderStateConfig(segment); }));
}

bool RenderingManager::normalizeEffectStage(std::string effectId,
                                            std::vector<RenderEffectParameterDto> effectParameters,
                                            ConfiguredRenderEffectStage& normalizedStage) const
{
    normalizedStage.requestedEffectId = std::move(effectId);
    normalizedStage.enabled = true;

    if (normalizedStage.requestedEffectId.empty() || effectManager_ == nullptr)
    {
        normalizedStage.parameterValues = std::move(effectParameters);
        return true;
    }

    const render::EffectRegistration* registration = effectManager_->find(normalizedStage.requestedEffectId);
    if (registration == nullptr)
    {
        normalizedStage.parameterValues = std::move(effectParameters);
        return true;
    }

    normalizedStage.parameterValues.reserve(registration->parameters.size());

    for (const render::EffectParameterDescriptor& descriptor : registration->parameters)
    {
        const auto suppliedIterator = std::find_if(effectParameters.begin(), effectParameters.end(),
                                                   [&descriptor](const RenderEffectParameterDto& parameter)
                                                   { return parameter.id == descriptor.id; });

        render::EffectParameterValue normalizedValue = descriptor.initialValue;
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
                                                     [&parameter](const render::EffectParameterDescriptor& descriptor)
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

        normalizedStages.push_back(std::move(normalizedStage));
    }

    return true;
}

bool RenderingManager::canonicalizeParameterValue(const render::EffectParameterDescriptor& descriptor,
                                                  const render::EffectParameterValue& value,
                                                  render::EffectParameterValue& normalizedValue) const
{
    switch (descriptor.valueType)
    {
        case render::EffectParameterValueType::Integer:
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

        case render::EffectParameterValueType::Float:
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

        case render::EffectParameterValueType::Boolean:
            if (!std::holds_alternative<bool>(value))
            {
                return false;
            }

            normalizedValue = std::get<bool>(value);
            return true;

        case render::EffectParameterValueType::Enum:
        {
            if (!std::holds_alternative<std::string>(value))
            {
                return false;
            }

            const std::string& concreteValue = std::get<std::string>(value);
            const auto optionIterator = std::find_if(descriptor.options.begin(), descriptor.options.end(),
                                                     [&concreteValue](const render::EffectParameterOption& option)
                                                     { return option.id == concreteValue; });
            if (optionIterator == descriptor.options.end())
            {
                return false;
            }

            normalizedValue = concreteValue;
            return true;
        }

        case render::EffectParameterValueType::Color:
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

ConfiguredRenderSegmentState RenderingManager::toConfiguredRenderSegment(const SegmentRenderStateConfig& config) const
{
    ConfiguredRenderSegmentState segment;
    segment.segmentKey = config.segmentKey;
    segment.enabled = config.enabled;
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
    entry.enabled = segment.enabled;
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

} // namespace lumalink