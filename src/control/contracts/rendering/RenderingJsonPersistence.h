#pragma once

#include <ArduinoJson.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "control/contracts/rendering/RenderingJsonCodecDetail.h"
#include "kernel/ConfigurationManager.h"

namespace PicoLED
{

namespace RenderingManagerSerialization
{

namespace PersistenceDetail
{

template <typename TConfig> struct DocumentTraits;

template <> struct DocumentTraits<OutputsConfig>
{
    using Item = OutputConfig;

    static constexpr const char* DocumentKey = Detail::OutputsDocumentKey;
    static constexpr const char* CollectionKey = Detail::OutputJsonKeys::Outputs;

    [[nodiscard]] static std::vector<Item>& items(OutputsConfig& config) { return config.outputs; }
    [[nodiscard]] static const std::vector<Item>& items(const OutputsConfig& config) { return config.outputs; }
    [[nodiscard]] static Item parseItem(const JsonObjectConst& json) { return Detail::parseOutputConfig(json); }
    static void writeItem(JsonObject& json, const Item& item) { Detail::writeOutputConfig(json, item); }
};

template <> struct DocumentTraits<SegmentConfig>
{
    using Item = SegmentDefinitionConfig;

    static constexpr const char* DocumentKey = Detail::SegmentDocumentKey;
    static constexpr const char* CollectionKey = Detail::SegmentJsonKeys::Segments;

    [[nodiscard]] static std::vector<Item>& items(SegmentConfig& config) { return config.segments; }
    [[nodiscard]] static const std::vector<Item>& items(const SegmentConfig& config) { return config.segments; }
    [[nodiscard]] static Item parseItem(const JsonObjectConst& json)
    {
        return Detail::parseSegmentDefinitionConfig(json);
    }
    static void writeItem(JsonObject& json, const Item& item) { Detail::writeSegmentDefinitionConfig(json, item); }
};

template <> struct DocumentTraits<RenderStateConfig>
{
    using Item = SegmentRenderStateConfig;

    static constexpr const char* DocumentKey = Detail::RenderStateDocumentKey;
    static constexpr const char* CollectionKey = Detail::RenderStateJsonKeys::Segments;

    [[nodiscard]] static std::vector<Item>& items(RenderStateConfig& config) { return config.segments; }
    [[nodiscard]] static const std::vector<Item>& items(const RenderStateConfig& config) { return config.segments; }
    [[nodiscard]] static Item parseItem(const JsonObjectConst& json)
    {
        return Detail::parseSegmentRenderStateConfig(json);
    }
    static void writeItem(JsonObject& json, const Item& item) { Detail::writeSegmentRenderStateConfig(json, item); }
};

template <typename TConfig>
[[nodiscard]] inline TConfig readConfigDocument(ConfigurationManager& configurationManager,
                                                const TConfig& defaultValue = TConfig{})
{
    using Traits = DocumentTraits<TConfig>;

    const ConfigDocument document = configurationManager.readDocument(Traits::DocumentKey);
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
[[nodiscard]] inline bool writeConfigDocument(ConfigurationManager& configurationManager, const TConfig& config)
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

[[nodiscard]] inline OutputsConfig readOutputsConfigDocument(ConfigurationManager& configurationManager,
                                                             const OutputsConfig& defaultValue = OutputsConfig{})
{
    return PersistenceDetail::readConfigDocument(configurationManager, defaultValue);
}

[[nodiscard]] inline bool writeOutputsConfigDocument(ConfigurationManager& configurationManager,
                                                     const OutputsConfig& config)
{
    return PersistenceDetail::writeConfigDocument(configurationManager, config);
}

[[nodiscard]] inline SegmentConfig readSegmentConfigDocument(ConfigurationManager& configurationManager,
                                                             const SegmentConfig& defaultValue = SegmentConfig{})
{
    return PersistenceDetail::readConfigDocument(configurationManager, defaultValue);
}

[[nodiscard]] inline bool writeSegmentConfigDocument(ConfigurationManager& configurationManager,
                                                     const SegmentConfig& config)
{
    return PersistenceDetail::writeConfigDocument(configurationManager, config);
}

[[nodiscard]] inline RenderStateConfig
readRenderStateConfigDocument(ConfigurationManager& configurationManager,
                              const RenderStateConfig& defaultValue = RenderStateConfig{})
{
    return PersistenceDetail::readConfigDocument(configurationManager, defaultValue);
}

[[nodiscard]] inline bool writeRenderStateConfigDocument(ConfigurationManager& configurationManager,
                                                         const RenderStateConfig& config)
{
    return PersistenceDetail::writeConfigDocument(configurationManager, config);
}

} // namespace RenderingManagerSerialization

} // namespace PicoLED
