#include "RenderingManager.h"

#include <algorithm>
#include <functional>
#include <iterator>
#include <utility>

#include "RenderingConfigs.h"

namespace
{

enum class RenderStateChange : uint8_t
{
    None = 0,
    SegmentEnabled = 1U << 0,
    RenderMode = 1U << 1,
    PaletteParameters = 1U << 2,
    PaletteSelection = 1U << 3,
    EffectStages = 1U << 4,
};

constexpr RenderStateChange operator|(const RenderStateChange lhs, const RenderStateChange rhs)
{
    return static_cast<RenderStateChange>(static_cast<uint8_t>(lhs) | static_cast<uint8_t>(rhs));
}

RenderStateChange& operator|=(RenderStateChange& lhs, const RenderStateChange rhs)
{
    lhs = lhs | rhs;
    return lhs;
}

constexpr std::string_view OutputsDocumentKey = "rendering/outputs";
constexpr std::string_view SegmentDocumentKey = "rendering/segments";
constexpr std::string_view RenderStateDocumentKey = "rendering/render-state";

lumalink::ConfiguredRenderSegmentState makeDefaultConfiguredRenderSegment(const std::string_view segmentKey)
{
    lumalink::ConfiguredRenderSegmentState segment;
    segment.segmentKey = segmentKey;
    return segment;
}

lumalink::ConfiguredRenderSegmentState makeDisabledConfiguredRenderSegment(const std::string_view segmentKey)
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

lumalink::SegmentDefinitionConfig makeOutputBackedSegmentDefinition(const lumalink::OutputDefinition& output)
{
    lumalink::SegmentDefinitionConfig definition;
    definition.key = std::string(output.key);
    const std::string_view title =
        output.info.title.has_value() ? std::string_view(*output.info.title) : std::string_view{};
    definition.title = title.empty() ? definition.key : std::string(title);
    definition.curated = true;
    definition.runs.push_back(lumalink::SegmentRunConfig{
        .outputKey = definition.key,
        .physicalStart = 0,
        .physicalLength = output.info.length,
    });
    return definition;
}

RenderStateChange determineConfiguredSegmentChange(const lumalink::ConfiguredRenderSegmentState& current,
                                                   const lumalink::ConfiguredRenderSegmentState& updated)
{
    RenderStateChange changeMask = RenderStateChange::None;

    if (current.enabled != updated.enabled)
    {
        changeMask |= RenderStateChange::SegmentEnabled;
    }

    if (current.renderMode != updated.renderMode)
    {
        changeMask |= RenderStateChange::RenderMode;
    }

    if (current.paletteSource != updated.paletteSource)
    {
        changeMask |= RenderStateChange::PaletteSelection;
    }

    if (current.paletteParameters != updated.paletteParameters)
    {
        changeMask |= RenderStateChange::PaletteParameters;
    }

    if (current.effectStages != updated.effectStages)
    {
        changeMask |= RenderStateChange::EffectStages;
    }

    return changeMask;
}

bool upsertConfiguredSegment(std::vector<lumalink::ConfiguredRenderSegmentState>& segments,
                             lumalink::ConfiguredRenderSegmentState segment)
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
        return true;
    }

    const RenderStateChange changeMask = determineConfiguredSegmentChange(*iterator, segment);
    if (changeMask == RenderStateChange::None)
    {
        return false;
    }

    iterator->renderMode = segment.renderMode;
    iterator->enabled = segment.enabled;
    iterator->paletteSource = std::move(segment.paletteSource);
    iterator->paletteParameters = std::move(segment.paletteParameters);
    iterator->effectStages = std::move(segment.effectStages);
    return true;
}

bool removeConfiguredSegment(std::vector<lumalink::ConfiguredRenderSegmentState>& segments, std::string_view segmentKey)
{
    const auto iterator = std::find_if(segments.begin(), segments.end(),
                                       [segmentKey](const lumalink::ConfiguredRenderSegmentState& segment)
                                       { return segment.segmentKey == segmentKey; });
    if (iterator == segments.end())
    {
        return false;
    }

    segments.erase(iterator);
    return true;
}

void publishRenderCommands(lumalink::ThreadSafeQueue<lumalink::RenderCommandBatch>& renderCommandQueue,
                           lumalink::RenderCommandBatch&& commandBatch)
{
    if (commandBatch.empty())
    {
        return;
    }

    (void)renderCommandQueue.enqueue(std::move(commandBatch));
}

void appendEffectStageDiffCommands(const lumalink::ConfiguredRenderSegmentState& startWith,
                                   const lumalink::ConfiguredRenderSegmentState& moveTo,
                                   lumalink::RenderCommandBatch& commands)
{
    const std::size_t sharedPrefixCount = [&startWith, &moveTo]() -> std::size_t
    {
        const std::size_t compareCount = std::min(startWith.effectStages.size(), moveTo.effectStages.size());
        std::size_t index = 0;
        for (; index < compareCount; ++index)
        {
            if (!(startWith.effectStages[index] == moveTo.effectStages[index]))
            {
                break;
            }
        }

        return index;
    }();

    for (std::size_t index = startWith.effectStages.size(); index > sharedPrefixCount; --index)
    {
        commands.push_back(std::make_unique<lumalink::DeleteSegmentEffectStageRenderCommand>(
            moveTo.segmentKey, static_cast<uint32_t>(index - 1U)));
    }

    for (std::size_t index = sharedPrefixCount; index < moveTo.effectStages.size(); ++index)
    {
        commands.push_back(std::make_unique<lumalink::SetSegmentEffectStageRenderCommand>(
            moveTo.segmentKey, static_cast<uint32_t>(index), moveTo.effectStages[index]));
    }
}

lumalink::RenderCommandBatch diffConfiguredRenderSegmentState(
    const lumalink::ConfiguredRenderSegmentState& startWith,
    const lumalink::ConfiguredRenderSegmentState& moveTo)
{
    lumalink::RenderCommandBatch commands;
    if (startWith == moveTo)
    {
        return commands;
    }

    if (startWith.segmentKey != moveTo.segmentKey)
    {
        if (!startWith.segmentKey.empty())
        {
            commands.push_back(std::make_unique<lumalink::DeleteSegmentRenderCommand>(startWith.segmentKey));
        }

        commands.push_back(std::make_unique<lumalink::AddSegmentRenderCommand>(moveTo, std::nullopt));
        return commands;
    }

    if (startWith.enabled != moveTo.enabled)
    {
        commands.push_back(std::make_unique<lumalink::SetSegmentEnabledRenderCommand>(moveTo.segmentKey,
                                                                                       moveTo.enabled));
    }

    if (startWith.renderMode != moveTo.renderMode)
    {
        commands.push_back(
            std::make_unique<lumalink::SetSegmentRenderModeRenderCommand>(moveTo.segmentKey, moveTo.renderMode));
    }

    if (startWith.paletteSource != moveTo.paletteSource || startWith.paletteParameters != moveTo.paletteParameters)
    {
        commands.push_back(std::make_unique<lumalink::SetSegmentPaletteRenderCommand>(
            moveTo.segmentKey, moveTo.paletteSource, moveTo.paletteParameters));
    }

    if (startWith.effectStages != moveTo.effectStages)
    {
        appendEffectStageDiffCommands(startWith, moveTo, commands);
    }

    return commands;
}

} // namespace

namespace lumalink
{

RenderingManager::RenderingManager(ConfigurationManager& configurationManager,
                                   ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue)
    : configurationManager_(configurationManager), renderCommandQueue_(renderCommandQueue)
{
}

bool RenderingManager::begin()
{
    if (initialized_)
    {
        return true;
    }

    outputsConfig_ =
        configurationManager_.readDocumentModel<OutputsConfig, OutputsConfigDocumentSpec>(OutputsDocumentKey)
            .value_or(OutputsConfig{});

    segmentConfig_ =
        configurationManager_.readDocumentModel<SegmentConfig, SegmentConfigDocumentSpec>(SegmentDocumentKey)
            .value_or(SegmentConfig{});
    const RenderStateConfig persistedRenderState =
        configurationManager_
            .readDocumentModel<RenderStateConfig, RenderStateConfigDocumentSpec>(RenderStateDocumentKey)
            .value_or(RenderStateConfig{});

    std::vector<ConfiguredRenderSegmentState> candidateSegments;
    if (!segmentConfig_.segments.empty())
    {
        for (const SegmentRenderStateConfig& persistedSegment : persistedRenderState.segments)
        {
            if (hasSegmentDefinition(persistedSegment.segmentKey))
            {
                (void)upsertConfiguredSegment(candidateSegments, toConfiguredRenderSegment(persistedSegment));
            }
        }
    }
    else
    {
        for (const SegmentRenderStateConfig& persistedSegment : persistedRenderState.segments)
        {
            (void)upsertConfiguredSegment(candidateSegments, toConfiguredRenderSegment(persistedSegment));
        }
    }

    const RenderStateConfig normalizedRenderState =
        buildRenderStateConfig(candidateSegments, [this](const ConfiguredRenderSegmentState& segment)
                               { return toSegmentRenderStateConfig(segment); });
    if (!(normalizedRenderState == persistedRenderState) &&
        !configurationManager_.writeDocumentModel<RenderStateConfig, RenderStateConfigDocumentSpec>(
            RenderStateDocumentKey, normalizedRenderState))
    {
        return false;
    }

    configuredSegments_ = std::move(candidateSegments);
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
        if (existingOutput.key == outputKey)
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

    if (!configurationManager_.writeDocumentModel<OutputsConfig, OutputsConfigDocumentSpec>(OutputsDocumentKey,
                                                                                            nextOutputs))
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
    bool createdSegmentState = false;
    if (!replaced && !containsConfiguredSegment(nextConfiguredSegments, outputKey))
    {
        createdSegmentState =
            upsertConfiguredSegment(nextConfiguredSegments, makeDisabledConfiguredRenderSegment(outputKey));
    }

    if (createdSegmentDefinition && !configurationManager_.writeDocumentModel<SegmentConfig, SegmentConfigDocumentSpec>(
                                        SegmentDocumentKey, nextSegmentConfig))
    {
        return false;
    }

    if (createdSegmentState && !persistConfiguredState(nextConfiguredSegments))
    {
        return false;
    }

    outputsConfig_ = std::move(nextOutputs);
    segmentConfig_ = std::move(nextSegmentConfig);
    configuredSegments_ = std::move(nextConfiguredSegments);

    RenderCommandBatch commands;
    const auto outputIterator =
        std::find_if(outputsConfig_.outputs.begin(), outputsConfig_.outputs.end(),
                     [&outputKey](const OutputDefinition& config) { return config.key == outputKey; });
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
                  [outputKey](const OutputDefinition& outputConfig) { return outputConfig.key == outputKey; });

    SegmentConfig nextSegmentConfig = segmentConfig_;
    std::vector<ConfiguredRenderSegmentState> nextConfiguredSegments = configuredSegments_;
    removeSegmentsMappedToOutput(outputKey, nextSegmentConfig, nextConfiguredSegments);

    if (!configurationManager_.writeDocumentModel<OutputsConfig, OutputsConfigDocumentSpec>(OutputsDocumentKey,
                                                                                            nextOutputs))
    {
        return false;
    }

    if (nextSegmentConfig.segments.size() != segmentConfig_.segments.size() &&
        !configurationManager_.writeDocumentModel<SegmentConfig, SegmentConfigDocumentSpec>(SegmentDocumentKey,
                                                                                            nextSegmentConfig))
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

    RenderCommandBatch commands;
    commands.push_back(std::make_unique<DeleteOutputRenderCommand>(std::string(outputKey)));
    publishRenderCommands(renderCommandQueue_, std::move(commands));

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

    if (!configurationManager_.writeDocumentModel<SegmentConfig, SegmentConfigDocumentSpec>(SegmentDocumentKey,
                                                                                            nextSegmentConfig))
    {
        return false;
    }

    segmentConfig_ = std::move(nextSegmentConfig);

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

    publishRenderCommands(renderCommandQueue_, std::move(commands));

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

    if (!configurationManager_.writeDocumentModel<SegmentConfig, SegmentConfigDocumentSpec>(SegmentDocumentKey,
                                                                                            nextSegmentConfig))
    {
        return false;
    }

    std::vector<ConfiguredRenderSegmentState> candidateSegments = configuredSegments_;
    const bool removedConfiguredSegment = removeConfiguredSegment(candidateSegments, segmentKey);
    if (removedConfiguredSegment && !persistConfiguredState(candidateSegments))
    {
        return false;
    }

    segmentConfig_ = std::move(nextSegmentConfig);
    configuredSegments_ = std::move(candidateSegments);

    RenderCommandBatch commands;
    commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(std::string(segmentKey)));
    publishRenderCommands(renderCommandQueue_, std::move(commands));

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
    if (const ConfiguredRenderSegmentState* existingSegment = findConfiguredSegment(configuredSegments_, segmentKey);
        existingSegment != nullptr)
    {
        previousSegment = *existingSegment;
    }

    std::vector<ConfiguredRenderSegmentState> candidateSegments = configuredSegments_;
    if (!upsertConfiguredSegment(candidateSegments, std::move(segment)))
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
    if (const ConfiguredRenderSegmentState* existingSegment = findConfiguredSegment(configuredSegments_, segmentKey);
        existingSegment != nullptr)
    {
        previousSegment = *existingSegment;
    }

    std::vector<ConfiguredRenderSegmentState> candidateSegments = configuredSegments_;
    if (!removeConfiguredSegment(candidateSegments, segmentKey))
    {
        return false;
    }

    if (!persistConfiguredState(candidateSegments))
    {
        return false;
    }

    configuredSegments_ = std::move(candidateSegments);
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
    RenderCommandBatch commands;
    commands.push_back(std::make_unique<SetGlobalLightStateRenderCommand>(globalLightEnabled_));
    publishRenderCommands(renderCommandQueue_, std::move(commands));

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
    RenderCommandBatch commands;
    commands.push_back(std::make_unique<SetGlobalBrightnessRenderCommand>(globalBrightness_));
    publishRenderCommands(renderCommandQueue_, std::move(commands));

    return true;
}

const OutputDefinition* RenderingManager::findOutputByKey(const std::string_view outputKey) const
{
    const auto iterator = std::find_if(outputsConfig_.outputs.begin(), outputsConfig_.outputs.end(),
                                       [outputKey](const OutputDefinition& outputConfig)
                                       { return outputConfig.key == outputKey; });
    return iterator == outputsConfig_.outputs.end() ? nullptr : &(*iterator);
}

const SegmentDefinitionConfig* RenderingManager::findSegmentDefinitionByKey(const std::string_view segmentKey) const
{
    return findSegmentDefinition(segmentConfig_.segments, segmentKey);
}

const ConfiguredRenderSegmentState* RenderingManager::findConfiguredSegmentByKey(
    const std::string_view segmentKey) const
{
    return findConfiguredSegment(configuredSegments_, segmentKey);
}

std::vector<ActiveConfiguredSegmentSummary> RenderingManager::listActiveConfiguredSegmentSummaries() const
{
    std::vector<ActiveConfiguredSegmentSummary> summaries;
    summaries.reserve(configuredSegments_.size());

    for (const ConfiguredRenderSegmentState& segment : configuredSegments_)
    {
        summaries.push_back(ActiveConfiguredSegmentSummary{.segmentKey = segment.segmentKey});
    }

    return summaries;
}

bool RenderingManager::isSegmentKeyAllowed(const std::string_view segmentKey) const
{
    if (segmentKey.empty())
    {
        return false;
    }

    if (segmentConfig_.segments.empty())
    {
        return true;
    }

    return findSegmentDefinitionByKey(segmentKey) != nullptr;
}

bool RenderingManager::hasOutputDefinition(const std::string_view outputKey) const
{
    return findOutputByKey(outputKey) != nullptr;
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
                                                    std::vector<ConfiguredRenderSegmentState>& configuredSegments) const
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
        (void)removeConfiguredSegment(configuredSegments, segmentKey);
    }
}

void RenderingManager::publishFullState()
{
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

        commands.push_back(
            std::make_unique<AddOutputRenderCommand>(std::string(outputConfig.key), std::move(outputDocument)));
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
    if (previousSegment == nullptr && currentSegment == nullptr)
    {
        return;
    }

    const std::string_view segmentKey = currentSegment != nullptr ? std::string_view(currentSegment->segmentKey)
                                                                  : std::string_view(previousSegment->segmentKey);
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

    commands = diffConfiguredRenderSegmentState(*previousSegment, *currentSegment);

    publishRenderCommands(renderCommandQueue_, std::move(commands));
}

bool RenderingManager::hasSegmentDefinition(const std::string_view segmentKey) const
{
    return findSegmentDefinitionByKey(segmentKey) != nullptr;
}

bool RenderingManager::persistConfiguredState(const std::span<const ConfiguredRenderSegmentState> configuredSegments)
{
    return configurationManager_.writeDocumentModel<RenderStateConfig, RenderStateConfigDocumentSpec>(
        RenderStateDocumentKey,
        buildRenderStateConfig(configuredSegments, [this](const ConfiguredRenderSegmentState& segment)
                               { return toSegmentRenderStateConfig(segment); }));
}

bool RenderingManager::normalizeEffectStage(std::string effectId, JsonDocument effectParameters,
                                            ConfiguredRenderEffectStage& normalizedStage) const
{
    normalizedStage.requestedEffectId = std::move(effectId);
    normalizedStage.enabled = true;

    if (normalizedStage.requestedEffectId.empty())
    {
        normalizedStage.parameterValues = std::move(effectParameters);
        return true;
    }

    normalizedStage.parameterValues = std::move(effectParameters);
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

ConfiguredRenderSegmentState RenderingManager::toConfiguredRenderSegment(const SegmentRenderStateConfig& config) const
{
    ConfiguredRenderSegmentState segment;
    segment.segmentKey = config.segmentKey;
    segment.enabled = config.enabled;
    segment.renderMode = config.renderMode;
    segment.paletteSource = config.paletteSource;
    segment.paletteParameters = render::cloneJsonDocument(config.paletteParameters.values.as<JsonVariantConst>());

    segment.effectStages.reserve(config.effectStages.size());
    for (const RenderEffectStageConfig& effectStageConfig : config.effectStages)
    {
        ConfiguredRenderEffectStage normalizedStage;
        normalizedStage.enabled = effectStageConfig.enabled;
        if (!normalizeEffectStage(effectStageConfig.effectId,
                                  render::cloneJsonDocument(effectStageConfig.parameters.as<JsonVariantConst>()),
                                  normalizedStage))
        {
            normalizedStage.requestedEffectId = effectStageConfig.effectId;
            normalizedStage.parameterValues =
                render::cloneJsonDocument(effectStageConfig.parameters.as<JsonVariantConst>());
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
    entry.paletteParameters.values = render::cloneJsonDocument(segment.paletteParameters.as<JsonVariantConst>());
    entry.effectStages.reserve(segment.effectStages.size());
    for (const ConfiguredRenderEffectStage& effectStage : segment.effectStages)
    {
        RenderEffectStageConfig stageConfig;
        stageConfig.effectId = effectStage.requestedEffectId;
        stageConfig.enabled = effectStage.enabled;
        stageConfig.parameters = render::cloneJsonDocument(effectStage.parameterValues.as<JsonVariantConst>());

        entry.effectStages.push_back(std::move(stageConfig));
    }

    return entry;
}

} // namespace lumalink