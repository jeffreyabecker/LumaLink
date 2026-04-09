#include "kernel/RenderingManager.h"

#include <algorithm>
#include <functional>
#include <utility>

#include "config/RenderingConfigs.h"
#include "kernel/EffectManager.h"
#include "render/OutputConfigJson.h"
#include "render/OutputFactory.h"
#include "render/RenderingJsonSupport.h"
#include "render/OutputJson.h"

namespace
{

namespace RenderingManagerSerialization
{

namespace PersistenceDetail
{

template <typename TConfig> struct DocumentTraits;

template <> struct DocumentTraits<lumalink::OutputsConfig>
{
    using Item = lumalink::OutputDefinition;

    static constexpr const char* DocumentKey = lumalink::rendering_json::Detail::OutputsDocumentKey;
    static constexpr const char* CollectionKey = lumalink::rendering_json::Detail::OutputJsonKeys::Outputs;

    [[nodiscard]] static std::vector<Item>& items(lumalink::OutputsConfig& config) { return config.outputs; }
    [[nodiscard]] static const std::vector<Item>& items(const lumalink::OutputsConfig& config)
    {
        return config.outputs;
    }
    [[nodiscard]] static Item parseItem(const JsonObjectConst& json) { return lumalink::OutputDefinition(json); }
    static void writeItem(JsonObject& json, const Item& item)
    {
        JsonDocument document = lumalink::cloneOutputDocument(item);
        json.set(document.as<JsonVariantConst>());
    }
};

template <> struct DocumentTraits<lumalink::SegmentConfig>
{
    using Item = lumalink::SegmentDefinitionConfig;

    static constexpr const char* DocumentKey = lumalink::rendering_json::Detail::SegmentDocumentKey;
    static constexpr const char* CollectionKey = lumalink::rendering_json::Detail::SegmentJsonKeys::Segments;

    [[nodiscard]] static std::vector<Item>& items(lumalink::SegmentConfig& config) { return config.segments; }
    [[nodiscard]] static const std::vector<Item>& items(const lumalink::SegmentConfig& config)
    {
        return config.segments;
    }
    [[nodiscard]] static Item parseItem(const JsonObjectConst& json)
    {
        JsonDocument document;
        document.set(json);
        const auto decoded = lumalink::json::deserialize<Item, lumalink::SegmentDefinitionConfigSpec>(document);
        return decoded.has_value() ? *decoded : Item{};
    }
    static void writeItem(JsonObject& json, const Item& item)
    {
        JsonDocument document;
        const auto encoded = lumalink::json::serialize<lumalink::SegmentDefinitionConfigSpec>(item, document);
        if (encoded.has_value())
        {
            json.set(document.as<JsonVariantConst>());
        }
    }
};

template <> struct DocumentTraits<lumalink::RenderStateConfig>
{
    using Item = lumalink::SegmentRenderStateConfig;

    static constexpr const char* DocumentKey = lumalink::rendering_json::Detail::RenderStateDocumentKey;
    static constexpr const char* CollectionKey = lumalink::rendering_json::Detail::RenderStateJsonKeys::Segments;

    [[nodiscard]] static std::vector<Item>& items(lumalink::RenderStateConfig& config) { return config.segments; }
    [[nodiscard]] static const std::vector<Item>& items(const lumalink::RenderStateConfig& config)
    {
        return config.segments;
    }
    [[nodiscard]] static Item parseItem(const JsonObjectConst& json)
    {
        JsonDocument document;
        document.set(json);
        const auto decoded = lumalink::json::deserialize<Item, lumalink::SegmentRenderStateConfigSpec>(document);
        return decoded.has_value() ? *decoded : Item{};
    }
    static void writeItem(JsonObject& json, const Item& item)
    {
        JsonDocument document;
        const auto encoded = lumalink::json::serialize<lumalink::SegmentRenderStateConfigSpec>(item, document);
        if (encoded.has_value())
        {
            json.set(document.as<JsonVariantConst>());
        }
    }
};

template <typename TConfig>
[[nodiscard]] inline TConfig readConfigDocument(lumalink::ConfigurationManager& configurationManager,
                                                const TConfig& defaultValue = TConfig{})
{
    using Traits = DocumentTraits<TConfig>;

    const lumalink::ConfigDocument document = configurationManager.readDocument(Traits::DocumentKey);
    if (!document.exists || document.content.empty())
    {
        return defaultValue;
    }

    JsonDocument jsonDocument;
    const DeserializationError error =
        deserializeMsgPack(jsonDocument, document.content.data(), document.content.size());
    if (error)
    {
        return defaultValue;
    }

    const JsonObjectConst json = jsonDocument.as<JsonObjectConst>();
    if (json.isNull() || json.size() == 0)
    {
        return defaultValue;
    }

    TConfig config;
    JsonArrayConst itemsJson = json[Traits::CollectionKey].template as<JsonArrayConst>();
    std::vector<typename Traits::Item>& items = Traits::items(config);
    items.reserve(itemsJson.size());
    for (JsonVariantConst itemValue : itemsJson)
    {
        items.push_back(Traits::parseItem(itemValue.as<JsonObjectConst>()));
    }

    return config;
}

template <typename TConfig>
[[nodiscard]] inline bool writeConfigDocument(lumalink::ConfigurationManager& configurationManager,
                                              const TConfig& config)
{
    using Traits = DocumentTraits<TConfig>;

    JsonDocument jsonDocument;
    JsonObject json = jsonDocument.to<JsonObject>();
    JsonArray itemsJson = json[Traits::CollectionKey].template to<JsonArray>();
    for (const typename Traits::Item& item : Traits::items(config))
    {
        JsonObject itemJson = itemsJson.add<JsonObject>();
        Traits::writeItem(itemJson, item);
    }

    const size_t contentSize = measureMsgPack(jsonDocument);
    std::vector<uint8_t> content(contentSize);
    const size_t bytesWritten = serializeMsgPack(jsonDocument, content.data(), content.size());
    if (bytesWritten != content.size())
    {
        return false;
    }

    return configurationManager.writeDocument(Traits::DocumentKey,
                                              std::span<const uint8_t>(content.data(), content.size()));
}

} // namespace PersistenceDetail

[[nodiscard]] inline lumalink::OutputsConfig
readOutputsConfigDocument(lumalink::ConfigurationManager& configurationManager,
                          const lumalink::OutputsConfig& defaultValue = lumalink::OutputsConfig{})
{
    return RenderingManagerSerialization::PersistenceDetail::readConfigDocument(configurationManager, defaultValue);
}

[[nodiscard]] inline bool writeOutputsConfigDocument(lumalink::ConfigurationManager& configurationManager,
                                                     const lumalink::OutputsConfig& config)
{
    return RenderingManagerSerialization::PersistenceDetail::writeConfigDocument(configurationManager, config);
}

[[nodiscard]] inline lumalink::SegmentConfig
readSegmentConfigDocument(lumalink::ConfigurationManager& configurationManager,
                          const lumalink::SegmentConfig& defaultValue = lumalink::SegmentConfig{})
{
    return RenderingManagerSerialization::PersistenceDetail::readConfigDocument(configurationManager, defaultValue);
}

[[nodiscard]] inline bool writeSegmentConfigDocument(lumalink::ConfigurationManager& configurationManager,
                                                     const lumalink::SegmentConfig& config)
{
    return RenderingManagerSerialization::PersistenceDetail::writeConfigDocument(configurationManager, config);
}

[[nodiscard]] inline lumalink::RenderStateConfig
readRenderStateConfigDocument(lumalink::ConfigurationManager& configurationManager,
                              const lumalink::RenderStateConfig& defaultValue = lumalink::RenderStateConfig{})
{
    return RenderingManagerSerialization::PersistenceDetail::readConfigDocument(configurationManager, defaultValue);
}

[[nodiscard]] inline bool writeRenderStateConfigDocument(lumalink::ConfigurationManager& configurationManager,
                                                         const lumalink::RenderStateConfig& config)
{
    return RenderingManagerSerialization::PersistenceDetail::writeConfigDocument(configurationManager, config);
}

} // namespace RenderingManagerSerialization

constexpr std::string_view AllSegmentsWildcard = "*";

[[nodiscard]] lumalink::ConfiguredRenderSegmentState
makeDefaultConfiguredRenderSegment(const std::string_view segmentKey)
{
    lumalink::ConfiguredRenderSegmentState segment;
    segment.segmentKey = segmentKey;
    return segment;
}

[[nodiscard]] lumalink::ConfiguredRenderSegmentState
makeDisabledConfiguredRenderSegment(const std::string_view segmentKey)
{
    lumalink::ConfiguredRenderSegmentState segment = makeDefaultConfiguredRenderSegment(segmentKey);
    segment.enabled = false;
    return segment;
}

[[nodiscard]] lumalink::RenderStateConfig buildRenderStateConfig(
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

[[nodiscard]] bool containsConfiguredSegment(const std::span<const lumalink::ConfiguredRenderSegmentState> segments,
                                             const std::string_view segmentKey)
{
    return std::any_of(segments.begin(), segments.end(),
                       [segmentKey](const lumalink::ConfiguredRenderSegmentState& segment)
                       { return segment.segmentKey == segmentKey; });
}

[[nodiscard]] const lumalink::ConfiguredRenderSegmentState*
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

[[nodiscard]] const lumalink::SegmentDefinitionConfig*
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

[[nodiscard]] uint32_t outputPhysicalLength(const lumalink::OutputDefinition& output)
{
    return lumalink::outputLength(output);
}

[[nodiscard]] lumalink::SegmentDefinitionConfig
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

[[nodiscard]] lumalink::ConfiguredRenderEffectStage makeDisabledConfiguredRenderEffectStage()
{
    return lumalink::makeConfiguredRenderEffectStage({}, {}, false);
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

void publishRenderCommands(lumalink::IRenderCommandQueue* renderCommandQueue,
                           lumalink::RenderCommandBatch&& commandBatch)
{
    if (renderCommandQueue == nullptr || commandBatch.empty())
    {
        return;
    }

    (void)renderCommandQueue->enqueue(std::move(commandBatch));
}

void appendEffectStageMutationCommands(const lumalink::ConfiguredRenderSegmentState& previousSegment,
                                       const lumalink::ConfiguredRenderSegmentState& currentSegment,
                                       lumalink::RenderCommandBatch& commands)
{
    const std::size_t sharedPrefixCount = [&previousSegment, &currentSegment]() -> std::size_t
    {
        const std::size_t compareCount =
            std::min(previousSegment.effectStages.size(), currentSegment.effectStages.size());
        std::size_t index = 0;
        for (; index < compareCount; ++index)
        {
            if (!(previousSegment.effectStages[index] == currentSegment.effectStages[index]))
            {
                break;
            }
        }

        return index;
    }();

    for (std::size_t index = previousSegment.effectStages.size(); index > sharedPrefixCount; --index)
    {
        commands.push_back(std::make_unique<lumalink::DeleteSegmentEffectStageRenderCommand>(
            currentSegment.segmentKey, static_cast<uint32_t>(index - 1U)));
    }

    for (std::size_t index = sharedPrefixCount; index < currentSegment.effectStages.size(); ++index)
    {
        commands.push_back(std::make_unique<lumalink::SetSegmentEffectStageRenderCommand>(
            currentSegment.segmentKey, static_cast<uint32_t>(index), currentSegment.effectStages[index]));
    }
}

} // namespace

namespace lumalink
{

RenderingManager::RenderingManager(ConfigurationManager& configurationManager)
    : configurationManager_(configurationManager)
{
}

void RenderingManager::bindEffectManager(const EffectManager& effectManager)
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

    outputsConfig_ = RenderingManagerSerialization::readOutputsConfigDocument(configurationManager_);
    if (outputFactory_ == nullptr && !outputsConfig_.outputs.empty())
    {
        return false;
    }

    for (const OutputDefinition& output : outputsConfig_.outputs)
    {
        JsonDocument outputDocument = makeOutputConfigDocument(output);
        if (outputFactory_->validateConfig(outputDocument.as<JsonObjectConst>()).has_value())
        {
            return false;
        }
    }

    segmentConfig_ = RenderingManagerSerialization::readSegmentConfigDocument(configurationManager_);
    const RenderStateConfig persistedRenderState =
        RenderingManagerSerialization::readRenderStateConfigDocument(configurationManager_);

    ConfiguredRenderStateStore candidate;
    if (!segmentConfig_.segments.empty())
    {
        for (const SegmentRenderStateConfig& persistedSegment : persistedRenderState.segments)
        {
            if (hasSegmentDefinition(persistedSegment.segmentKey))
            {
                (void)candidate.upsertSegment(toConfiguredRenderSegment(persistedSegment));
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
        !RenderingManagerSerialization::writeRenderStateConfigDocument(configurationManager_, normalizedRenderState))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    stagedState_.reset();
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

    if (stagedState_.has_value())
    {
        stagedState_.reset();
    }

    if (outputFactory_ == nullptr)
    {
        return false;
    }

    JsonDocument outputConfigDocument = makeOutputConfigDocument(outputConfig);
    const JsonObjectConst outputConfigJson = outputConfigDocument.as<JsonObjectConst>();
    if (outputFactory_->validateConfig(outputConfigJson).has_value())
    {
        return false;
    }

    const std::string outputKey(lumalink::outputKey(outputConfigJson));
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

    for (const OutputDefinition& output : nextOutputs.outputs)
    {
        JsonDocument outputDocument = makeOutputConfigDocument(output);
        if (outputFactory_->validateConfig(outputDocument.as<JsonObjectConst>()).has_value())
        {
            return false;
        }
    }

    if (!RenderingManagerSerialization::writeOutputsConfigDocument(configurationManager_, nextOutputs))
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

    ConfiguredRenderStateStore nextConfiguredState = configuredState_;
    bool createdSegmentState = false;
    if (!replaced && !containsConfiguredSegment(nextConfiguredState.segments(), outputKey))
    {
        createdSegmentState = nextConfiguredState.upsertSegment(makeDisabledConfiguredRenderSegment(outputKey));
    }

    const uint32_t nextMappingGeneration =
        configuredState_.mappingGeneration() + ((createdSegmentDefinition || createdSegmentState) ? 1U : 0U);
    (void)nextConfiguredState.setTopologyGenerations(configuredState_.outputGeneration() + 1U, nextMappingGeneration);

    if (createdSegmentDefinition &&
        !RenderingManagerSerialization::writeSegmentConfigDocument(configurationManager_, nextSegmentConfig))
    {
        return false;
    }

    if ((createdSegmentState || nextConfiguredState.outputGeneration() != configuredState_.outputGeneration()) &&
        !persistConfiguredState(nextConfiguredState))
    {
        return false;
    }

    outputsConfig_ = std::move(nextOutputs);
    segmentConfig_ = std::move(nextSegmentConfig);
    configuredState_ = std::move(nextConfiguredState);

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

        commands.push_back(std::make_unique<AddOutputRenderCommand>(std::string(outputKey),
                                                                    makeOutputConfigDocument(*outputIterator)));

        const ConfiguredRenderSegmentState* configuredSegment =
            findConfiguredSegment(configuredState_.segments(), outputKey);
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

    if (stagedState_.has_value())
    {
        stagedState_.reset();
    }

    OutputsConfig nextOutputs = outputsConfig_;
    std::erase_if(nextOutputs.outputs, [outputKey](const OutputDefinition& outputConfig)
                  { return lumalink::outputKey(outputConfig) == outputKey; });

    SegmentConfig nextSegmentConfig = segmentConfig_;
    ConfiguredRenderStateStore nextConfiguredState = configuredState_;
    removeSegmentsMappedToOutput(outputKey, nextSegmentConfig, nextConfiguredState);

    const uint32_t nextMappingGeneration =
        configuredState_.mappingGeneration() +
        (nextSegmentConfig.segments.size() == segmentConfig_.segments.size() ? 0U : 1U);
    (void)nextConfiguredState.setTopologyGenerations(configuredState_.outputGeneration() + 1U, nextMappingGeneration);

    if (!RenderingManagerSerialization::writeOutputsConfigDocument(configurationManager_, nextOutputs))
    {
        return false;
    }

    if (nextSegmentConfig.segments.size() != segmentConfig_.segments.size() &&
        !RenderingManagerSerialization::writeSegmentConfigDocument(configurationManager_, nextSegmentConfig))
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

    if (stagedState_.has_value())
    {
        stagedState_.reset();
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

    if (!RenderingManagerSerialization::writeSegmentConfigDocument(configurationManager_, nextSegmentConfig))
    {
        return false;
    }

    segmentConfig_ = std::move(nextSegmentConfig);
    ConfiguredRenderStateStore nextConfiguredState = configuredState_;
    (void)nextConfiguredState.setTopologyGenerations(configuredState_.outputGeneration(),
                                                     configuredState_.mappingGeneration() + 1U);
    configuredState_ = std::move(nextConfiguredState);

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
                findConfiguredSegment(configuredState_.segments(), segmentDefinition.key);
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

    if (stagedState_.has_value())
    {
        stagedState_.reset();
    }

    SegmentConfig nextSegmentConfig = segmentConfig_;
    std::erase_if(nextSegmentConfig.segments,
                  [segmentKey](const SegmentDefinitionConfig& definition) { return definition.key == segmentKey; });

    if (!RenderingManagerSerialization::writeSegmentConfigDocument(configurationManager_, nextSegmentConfig))
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = configuredState_;
    const bool removedConfiguredSegment = candidate.removeSegment(segmentKey);
    if (removedConfiguredSegment && !persistConfiguredState(candidate))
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
        commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(std::string(segmentKey)));
        publishRenderCommands(renderCommandQueue_, std::move(commands));
    }

    return true;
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

bool RenderingManager::upsertSegment(ConfiguredRenderSegmentState segment)
{
    if (!initialized_)
    {
        return false;
    }

    if (stagedState_.has_value())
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

    if (stagedState_.has_value())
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

    if (stagedState_.has_value())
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

bool RenderingManager::setSegmentRenderMode(std::string_view segmentKey, const SegmentRenderMode renderMode)
{
    if (!initialized_)
    {
        return false;
    }

    if (stagedState_.has_value())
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

bool RenderingManager::setSegmentEnabled(std::string_view segmentKey, const bool enabled)
{
    if (!initialized_)
    {
        return false;
    }

    if (stagedState_.has_value())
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
        changed = candidate.setSegmentEnabled(target, enabled) || changed;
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

    if (stagedState_.has_value())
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

bool RenderingManager::setSegmentEffectStage(std::string_view segmentKey, const uint32_t stageIndex,
                                             ConfiguredRenderEffectStage effectStage)
{
    if (!initialized_)
    {
        return false;
    }

    if (stagedState_.has_value())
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

bool RenderingManager::setSegmentEffectStages(std::string_view segmentKey,
                                              std::vector<ConfiguredRenderEffectStage> effectStages)
{
    if (!initialized_)
    {
        return false;
    }

    if (stagedState_.has_value())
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
        const ConfiguredRenderSegmentState* existingSegment = findConfiguredSegment(candidate.segments(), target);
        if (existingSegment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *existingSegment;
        updated.effectStages = normalizedStages;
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

    if (stagedState_.has_value())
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

bool RenderingManager::setSegmentDisplay(std::string_view segmentKey, std::vector<lw::Color> colors)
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

bool RenderingManager::stageSegment(ConfiguredRenderSegmentState segment)
{
    if (!initialized_)
    {
        return false;
    }

    if (!segmentConfig_.segments.empty() && !hasSegmentDefinition(segment.segmentKey))
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = stagedState_.has_value() ? *stagedState_ : configuredState_;
    if (!candidate.upsertSegment(segment) && !candidate.hasEquivalentSegment(segment))
    {
        return false;
    }

    stagedState_ = std::move(candidate);
    return true;
}

bool RenderingManager::stageRemoveSegment(std::string_view segmentKey)
{
    if (!initialized_)
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = stagedState_.has_value() ? *stagedState_ : configuredState_;
    if (!candidate.removeSegment(segmentKey))
    {
        if (stagedState_.has_value() && containsConfiguredSegment(configuredState_.segments(), segmentKey))
        {
            stagedState_ = std::move(candidate);
            return true;
        }

        return false;
    }

    stagedState_ = std::move(candidate);
    return true;
}

bool RenderingManager::stageClearSegments()
{
    if (!initialized_)
    {
        return false;
    }

    if (!segmentConfig_.segments.empty())
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = stagedState_.has_value() ? *stagedState_ : configuredState_;
    if (!candidate.clear())
    {
        return false;
    }

    stagedState_ = std::move(candidate);
    return true;
}

bool RenderingManager::stageSegmentRenderMode(std::string_view segmentKey, const SegmentRenderMode renderMode)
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

    ConfiguredRenderStateStore candidate = stagedState_.has_value() ? *stagedState_ : configuredState_;
    bool changed = false;
    for (const std::string& target : targets)
    {
        changed = candidate.setSegmentRenderMode(target, renderMode) || changed;
    }

    if (!changed)
    {
        return false;
    }

    stagedState_ = std::move(candidate);
    return true;
}

bool RenderingManager::stageSegmentEnabled(std::string_view segmentKey, const bool enabled)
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

    ConfiguredRenderStateStore candidate = stagedState_.has_value() ? *stagedState_ : configuredState_;
    bool changed = false;
    for (const std::string& target : targets)
    {
        changed = candidate.setSegmentEnabled(target, enabled) || changed;
    }

    if (!changed)
    {
        return false;
    }

    stagedState_ = std::move(candidate);
    return true;
}

bool RenderingManager::stageSegmentPalette(std::string_view segmentKey, std::string paletteSource,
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

    ConfiguredRenderStateStore candidate = stagedState_.has_value() ? *stagedState_ : configuredState_;
    bool changed = false;
    for (const std::string& target : targets)
    {
        changed = candidate.setSegmentPalette(target, paletteSource, paletteParameters) || changed;
    }

    if (!changed)
    {
        return false;
    }

    stagedState_ = std::move(candidate);
    return true;
}

bool RenderingManager::stageSegmentEffectStage(std::string_view segmentKey, const uint32_t stageIndex,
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

    ConfiguredRenderStateStore candidate = stagedState_.has_value() ? *stagedState_ : configuredState_;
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

    stagedState_ = std::move(candidate);
    return true;
}

bool RenderingManager::stageSegmentEffectStages(std::string_view segmentKey,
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

    ConfiguredRenderStateStore candidate = stagedState_.has_value() ? *stagedState_ : configuredState_;
    bool changed = false;
    for (const std::string& target : targets)
    {
        const ConfiguredRenderSegmentState* existingSegment = findConfiguredSegment(candidate.segments(), target);
        if (existingSegment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *existingSegment;
        updated.effectStages = normalizedStages;
        changed = candidate.upsertSegment(std::move(updated)) || changed;
    }

    if (!changed)
    {
        return false;
    }

    stagedState_ = std::move(candidate);
    return true;
}

bool RenderingManager::stageRemoveSegmentEffectStage(std::string_view segmentKey, const uint32_t stageIndex)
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

    ConfiguredRenderStateStore candidate = stagedState_.has_value() ? *stagedState_ : configuredState_;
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

    stagedState_ = std::move(candidate);
    return true;
}

bool RenderingManager::applyStagedSegments()
{
    if (!initialized_ || !stagedState_.has_value())
    {
        return false;
    }

    if (!persistConfiguredState(*stagedState_))
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    configuredState_ = std::move(*stagedState_);
    stagedState_.reset();
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::discardStagedSegments()
{
    if (!initialized_ || !stagedState_.has_value())
    {
        return false;
    }

    stagedState_.reset();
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
    commands.reserve(outputsConfig_.outputs.size() + segments.size() + 4U);

    for (const OutputDefinition& outputConfig : outputsConfig_.outputs)
    {
        commands.push_back(std::make_unique<AddOutputRenderCommand>(std::string(lumalink::outputKey(outputConfig)),
                                                                    makeOutputConfigDocument(outputConfig)));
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

void RenderingManager::publishConfiguredSegmentChanges(
    const std::vector<ConfiguredRenderSegmentState>& previousSegments,
    const std::vector<ConfiguredRenderSegmentState>& currentSegments)
{
    if (renderCommandQueue_ == nullptr)
    {
        return;
    }

    RenderCommandBatch commands;
    commands.reserve(previousSegments.size() + (currentSegments.size() * 9U));

    const auto shouldPublishRuntimeSegment = [this](const std::string_view segmentKey) -> bool
    {
        if (segmentConfig_.segments.empty())
        {
            return true;
        }

        const SegmentDefinitionConfig* definition = findSegmentDefinition(segmentConfig_.segments, segmentKey);
        return definition != nullptr && definition->curated;
    };

    for (const ConfiguredRenderSegmentState& previousSegment : previousSegments)
    {
        if (!shouldPublishRuntimeSegment(previousSegment.segmentKey))
        {
            continue;
        }

        if (!containsConfiguredSegment(currentSegments, previousSegment.segmentKey))
        {
            commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(previousSegment.segmentKey));
        }
    }

    for (const ConfiguredRenderSegmentState& currentSegment : currentSegments)
    {
        if (!shouldPublishRuntimeSegment(currentSegment.segmentKey))
        {
            continue;
        }

        const ConfiguredRenderSegmentState* previousSegment =
            findConfiguredSegment(previousSegments, currentSegment.segmentKey);
        if (previousSegment == nullptr)
        {
            appendSegmentSnapshot(currentSegment, commands);
            continue;
        }

        const bool enabledChanged = previousSegment->enabled != currentSegment.enabled;
        const bool renderModeChanged = previousSegment->renderMode != currentSegment.renderMode;
        const bool paletteChanged = previousSegment->paletteSource != currentSegment.paletteSource;
        const bool paletteParametersChanged = previousSegment->paletteParameters != currentSegment.paletteParameters;
        const bool effectStagesChanged = previousSegment->effectStages != currentSegment.effectStages;
        const bool hasTopologyDefinition = hasSegmentDefinition(currentSegment.segmentKey);
        if (hasTopologyDefinition &&
            (enabledChanged || renderModeChanged || paletteChanged || paletteParametersChanged || effectStagesChanged))
        {
            appendSegmentSnapshot(currentSegment, commands);
            continue;
        }

        if (enabledChanged)
        {
            commands.push_back(
                std::make_unique<SetSegmentEnabledRenderCommand>(currentSegment.segmentKey, currentSegment.enabled));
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
            appendEffectStageMutationCommands(*previousSegment, currentSegment, commands);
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
    return RenderingManagerSerialization::writeRenderStateConfigDocument(
        configurationManager_,
        buildRenderStateConfig(configuredState.segments(), [this](const ConfiguredRenderSegmentState& segment)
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

std::vector<std::string> RenderingManager::resolveSegmentMutationTargets(const std::string_view segmentKey) const
{
    std::vector<std::string> targets;
    const std::span<const ConfiguredRenderSegmentState> segments =
        stagedState_.has_value() ? stagedState_->segments() : configuredState_.segments();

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