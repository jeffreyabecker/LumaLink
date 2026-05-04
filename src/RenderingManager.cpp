#include "RenderingManager.h"

#include <algorithm>
#include <functional>
#include <iterator>
#include <optional>
#include <utility>

#include "SegmentRendering.h"

namespace
{

lumalink::SegmentRendering makeDefaultConfiguredRenderSegment(const std::string_view segmentKey)
{
    lumalink::SegmentRendering segment;
    segment.segmentKey = segmentKey;
    return segment;
}

lumalink::SegmentRendering makeDisabledConfiguredRenderSegment(const std::string_view segmentKey)
{
    lumalink::SegmentRendering segment = makeDefaultConfiguredRenderSegment(segmentKey);
    segment.enabled = false;
    return segment;
}

lumalink::SegmentDefinition makeOutputBackedSegmentDefinition(const lumalink::OutputDefinition& output)
{
    lumalink::SegmentDefinition definition;
    definition.key = std::string(output.key);
    const std::string_view title =
        output.info.title.has_value() ? std::string_view(*output.info.title) : std::string_view{};
    definition.title = title.empty() ? definition.key : std::string(title);
    definition.curated = true;
    definition.runs.push_back(lumalink::SegmentRun{
        .outputKey = definition.key,
        .physicalStart = 0,
        .physicalLength = output.info.length,
    });
    return definition;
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

void appendEffectStageDiffCommands(const lumalink::SegmentRendering& startWith,
                                   const lumalink::SegmentRendering& moveTo, lumalink::RenderCommandBatch& commands)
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

lumalink::RenderCommandBatch diffConfiguredRenderSegmentState(const lumalink::SegmentRendering& startWith,
                                                              const lumalink::SegmentRendering& moveTo)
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
        commands.push_back(
            std::make_unique<lumalink::SetSegmentEnabledRenderCommand>(moveTo.segmentKey, moveTo.enabled));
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
    : configurationManager_(configurationManager), renderCommandQueue_(renderCommandQueue),
      outputStore_(configurationManager), segmentDefinitionStore_(configurationManager),
      segmentRenderingStore_(configurationManager)
{
}

bool RenderingManager::begin()
{
    if (initialized_)
    {
        return true;
    }

    if (!outputStore_.begin() || !segmentDefinitionStore_.begin() ||
        !segmentRenderingStore_.begin(segmentDefinitionStore_.list()))
    {
        return false;
    }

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

    const SegmentDefinition autoSegmentDefinition = makeOutputBackedSegmentDefinition(outputConfig);
    const bool replaced = outputStore_.contains(outputKey);

    if (!outputStore_.upsert(std::move(outputConfig)))
    {
        return false;
    }

    if (!replaced && !hasSegmentDefinition(outputKey))
    {
        if (!segmentDefinitionStore_.upsert(autoSegmentDefinition))
        {
            return false;
        }
    }

    if (!replaced && !segmentRenderingStore_.contains(outputKey) &&
        !segmentRenderingStore_.upsert(makeDisabledConfiguredRenderSegment(outputKey)))
    {
        return false;
    }

    RenderCommandBatch commands;
    const std::optional<OutputDefinition> outputDefinition = outputStore_.findByKey(outputKey);
    if (!outputDefinition.has_value())
    {
        return false;
    }

    JsonDocument outputDocument;
    const auto encoded = lumalink::json::serialize<OutputDefinitionSpec>(*outputDefinition, outputDocument);
    if (!encoded.has_value())
    {
        return false;
    }

    commands.push_back(std::make_unique<AddOutputRenderCommand>(std::string(outputKey), std::move(outputDocument)));

    const std::optional<SegmentRendering> configuredSegment = segmentRenderingStore_.findByKey(outputKey);
    if (configuredSegment.has_value() && hasSegmentDefinition(outputKey))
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

    if (!outputStore_.remove(outputKey))
    {
        return false;
    }

    const std::optional<std::vector<std::string>> removedSegmentKeys =
        segmentDefinitionStore_.removeMappedToOutput(outputKey);
    if (!removedSegmentKeys.has_value())
    {
        return false;
    }

    if (!segmentRenderingStore_.removeAll(*removedSegmentKeys))
    {
        return false;
    }

    RenderCommandBatch commands;
    commands.push_back(std::make_unique<DeleteOutputRenderCommand>(std::string(outputKey)));
    publishRenderCommands(renderCommandQueue_, std::move(commands));

    return true;
}

bool RenderingManager::addSegmentDefinition(SegmentDefinition segmentDefinition)
{
    if (!initialized_ || !segmentDefinitionReferencesKnownOutputs(segmentDefinition) || segmentDefinition.key.empty())
    {
        return false;
    }

    std::optional<SegmentDefinition> previousDefinition;
    if (const std::optional<SegmentDefinition> existingDefinition =
            segmentDefinitionStore_.findByKey(segmentDefinition.key);
        existingDefinition.has_value())
    {
        previousDefinition = *existingDefinition;
    }

    if (!segmentDefinitionStore_.upsert(segmentDefinition))
    {
        return false;
    }

    RenderCommandBatch commands;
    const bool wasCurated = previousDefinition.has_value() && previousDefinition->curated;
    if (wasCurated && !segmentDefinition.curated)
    {
        commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(segmentDefinition.key));
    }
    else if (segmentDefinition.curated)
    {
        const std::optional<SegmentRendering> configuredSegment =
            segmentRenderingStore_.findByKey(segmentDefinition.key);
        const SegmentRendering runtimeSegment = configuredSegment.has_value()
                                                    ? *configuredSegment
                                                    : makeDisabledConfiguredRenderSegment(segmentDefinition.key);

        commands.push_back(std::make_unique<AddSegmentRenderCommand>(
            runtimeSegment, std::optional<SegmentDefinition>(std::move(segmentDefinition))));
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

    if (!segmentDefinitionStore_.remove(segmentKey))
    {
        return false;
    }

    if (segmentRenderingStore_.contains(segmentKey) && !segmentRenderingStore_.remove(segmentKey))
    {
        return false;
    }

    RenderCommandBatch commands;
    commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(std::string(segmentKey)));
    publishRenderCommands(renderCommandQueue_, std::move(commands));

    return true;
}

bool RenderingManager::upsertSegment(SegmentRendering segment)
{
    if (!initialized_)
    {
        return false;
    }

    if (!segmentDefinitionStore_.list().empty() && !hasSegmentDefinition(segment.segmentKey))
    {
        return false;
    }

    const std::string segmentKey = segment.segmentKey;
    std::optional<SegmentRendering> previousSegment;
    if (const std::optional<SegmentRendering> existingSegment = segmentRenderingStore_.findByKey(segmentKey);
        existingSegment.has_value())
    {
        previousSegment = *existingSegment;
    }

    if (!segmentRenderingStore_.upsert(std::move(segment)))
    {
        return false;
    }

    const std::optional<SegmentRendering> updatedSegment = segmentRenderingStore_.findByKey(segmentKey);
    if (!updatedSegment.has_value())
    {
        return false;
    }

    const SegmentRendering currentSegment = *updatedSegment;

    publishConfiguredSegmentChange(previousSegment.has_value() ? &(*previousSegment) : nullptr, &currentSegment);
    return true;
}

bool RenderingManager::removeSegment(std::string_view segmentKey)
{
    if (!initialized_)
    {
        return false;
    }

    std::optional<SegmentRendering> previousSegment;
    if (const std::optional<SegmentRendering> existingSegment = segmentRenderingStore_.findByKey(segmentKey);
        existingSegment.has_value())
    {
        previousSegment = *existingSegment;
    }

    if (!segmentRenderingStore_.remove(segmentKey))
    {
        return false;
    }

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

std::optional<OutputDefinition> RenderingManager::findOutputByKey(const std::string_view outputKey) const
{
    return outputStore_.findByKey(outputKey);
}

std::optional<SegmentDefinition> RenderingManager::findSegmentDefinitionByKey(const std::string_view segmentKey) const
{
    return segmentDefinitionStore_.findByKey(segmentKey);
}

std::optional<SegmentRendering> RenderingManager::findConfiguredSegmentByKey(const std::string_view segmentKey) const
{
    return segmentRenderingStore_.findByKey(segmentKey);
}

std::vector<std::string> RenderingManager::listActiveConfiguredSegmentKeys() const
{
    return segmentRenderingStore_.activeKeys();
}

bool RenderingManager::isSegmentKeyAllowed(const std::string_view segmentKey) const
{
    if (segmentKey.empty())
    {
        return false;
    }

    if (segmentDefinitionStore_.list().empty())
    {
        return true;
    }

    return findSegmentDefinitionByKey(segmentKey).has_value();
}

bool RenderingManager::hasOutputDefinition(const std::string_view outputKey) const
{
    return outputStore_.contains(outputKey);
}

bool RenderingManager::segmentDefinitionReferencesKnownOutputs(const SegmentDefinition& definition) const
{
    return std::all_of(definition.runs.begin(), definition.runs.end(), [this](const SegmentRun& run)
                       { return !run.outputKey.empty() && hasOutputDefinition(run.outputKey); });
}

bool RenderingManager::shouldPublishRuntimeSegment(const std::string_view segmentKey) const
{
    if (segmentDefinitionStore_.list().empty())
    {
        return true;
    }

    const std::optional<SegmentDefinition> definition = segmentDefinitionStore_.findByKey(segmentKey);
    return definition.has_value() && definition->curated;
}

void RenderingManager::publishFullState()
{
    const std::vector<SegmentRendering> segments = segmentRenderingStore_.list();
    const std::vector<OutputDefinition> outputs = outputStore_.list();
    const std::vector<SegmentDefinition> definitions = segmentDefinitionStore_.list();
    RenderCommandBatch commands;
    commands.reserve(outputs.size() + segments.size() + 4U);

    for (const OutputDefinition& outputConfig : outputs)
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

    if (definitions.empty())
    {
        for (const SegmentRendering& configuredSegment : segments)
        {
            commands.push_back(std::make_unique<AddSegmentRenderCommand>(configuredSegment, std::nullopt));
        }

        publishRenderCommands(renderCommandQueue_, std::move(commands));
        return;
    }

    for (const SegmentDefinition& definition : definitions)
    {
        if (!definition.curated)
        {
            continue;
        }

        const std::optional<SegmentRendering> configuredSegment = segmentRenderingStore_.findByKey(definition.key);
        const SegmentRendering runtimeSegment =
            configuredSegment.has_value() ? *configuredSegment : makeDisabledConfiguredRenderSegment(definition.key);

        commands.push_back(
            std::make_unique<AddSegmentRenderCommand>(runtimeSegment, std::optional<SegmentDefinition>(definition)));
    }

    publishRenderCommands(renderCommandQueue_, std::move(commands));
}

void RenderingManager::appendSegmentSnapshot(const SegmentRendering& segment, RenderCommandBatch& commands) const
{
    std::optional<SegmentDefinition> definition;
    const std::optional<SegmentDefinition> iterator = segmentDefinitionStore_.findByKey(segment.segmentKey);
    if (iterator.has_value())
    {
        definition = *iterator;
    }

    commands.push_back(std::make_unique<AddSegmentRenderCommand>(segment, std::move(definition)));
}

void RenderingManager::publishConfiguredSegmentChange(const SegmentRendering* previousSegment,
                                                      const SegmentRendering* currentSegment)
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
    return segmentDefinitionStore_.contains(segmentKey);
}

bool RenderingManager::normalizeEffectStage(std::string effectId, JsonDocument effectParameters,
                                            EffectStage& normalizedStage) const
{
    normalizedStage.effectId = std::move(effectId);
    normalizedStage.enabled = true;

    if (normalizedStage.effectId.empty())
    {
        normalizedStage.parameterValues = std::move(effectParameters);
        return true;
    }

    normalizedStage.parameterValues = std::move(effectParameters);
    return true;
}

bool RenderingManager::normalizeEffectStages(std::vector<EffectStage> effectStages,
                                             std::vector<EffectStage>& normalizedStages) const
{
    normalizedStages.clear();
    normalizedStages.reserve(effectStages.size());

    for (EffectStage& effectStage : effectStages)
    {
        EffectStage normalizedStage;
        normalizedStage.enabled = effectStage.enabled;

        if (!normalizeEffectStage(std::move(effectStage.effectId), std::move(effectStage.parameterValues),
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

} // namespace lumalink