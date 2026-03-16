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

[[nodiscard]] inline OutputsConfig readOutputsConfigDocument(ConfigurationManager& configurationManager,
                                                            const OutputsConfig& defaultValue = OutputsConfig{})
{
    const ConfigDocument document = configurationManager.readDocument(Detail::OutputsDocumentKey);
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

    OutputsConfig config;
    JsonArrayConst outputsJson = json[Detail::OutputJsonKeys::Outputs].as<JsonArrayConst>();
    config.outputs.reserve(outputsJson.size());
    for (JsonVariantConst outputValue : outputsJson)
    {
        config.outputs.push_back(Detail::parseOutputConfig(outputValue.as<JsonObjectConst>()));
    }

    return config;
}

[[nodiscard]] inline bool writeOutputsConfigDocument(ConfigurationManager& configurationManager,
                                                     const OutputsConfig& config)
{
    JsonDocument jsonDocument;
    JsonObject json = jsonDocument.to<JsonObject>();
    JsonArray outputsJson = json[Detail::OutputJsonKeys::Outputs].to<JsonArray>();
    for (const OutputConfig& output : config.outputs)
    {
        JsonObject outputJson = outputsJson.add<JsonObject>();
        Detail::writeOutputConfig(outputJson, output);
    }

    const size_t contentSize = measureMsgPack(jsonDocument);
    std::vector<uint8_t> content(contentSize);
    const size_t bytesWritten = serializeMsgPack(jsonDocument, content.data(), content.size());
    if (bytesWritten != content.size())
    {
        return false;
    }

    return configurationManager.writeDocument(Detail::OutputsDocumentKey,
                                              std::span<const uint8_t>(content.data(), content.size()));
}

[[nodiscard]] inline SegmentConfig readSegmentConfigDocument(ConfigurationManager& configurationManager,
                                                            const SegmentConfig& defaultValue = SegmentConfig{})
{
    const ConfigDocument document = configurationManager.readDocument(Detail::SegmentDocumentKey);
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

    SegmentConfig config;
    JsonArrayConst segmentsJson = json[Detail::SegmentJsonKeys::Segments].as<JsonArrayConst>();
    config.segments.reserve(segmentsJson.size());
    for (JsonVariantConst segmentValue : segmentsJson)
    {
        config.segments.push_back(Detail::parseSegmentDefinitionConfig(segmentValue.as<JsonObjectConst>()));
    }

    return config;
}

[[nodiscard]] inline bool writeSegmentConfigDocument(ConfigurationManager& configurationManager,
                                                     const SegmentConfig& config)
{
    JsonDocument jsonDocument;
    JsonObject json = jsonDocument.to<JsonObject>();
    JsonArray segmentsJson = json[Detail::SegmentJsonKeys::Segments].to<JsonArray>();
    for (const SegmentDefinitionConfig& segment : config.segments)
    {
        JsonObject segmentJson = segmentsJson.add<JsonObject>();
        Detail::writeSegmentDefinitionConfig(segmentJson, segment);
    }

    const size_t contentSize = measureMsgPack(jsonDocument);
    std::vector<uint8_t> content(contentSize);
    const size_t bytesWritten = serializeMsgPack(jsonDocument, content.data(), content.size());
    if (bytesWritten != content.size())
    {
        return false;
    }

    return configurationManager.writeDocument(Detail::SegmentDocumentKey,
                                              std::span<const uint8_t>(content.data(), content.size()));
}

[[nodiscard]] inline RenderStateConfig readRenderStateConfigDocument(ConfigurationManager& configurationManager,
                                                                    const RenderStateConfig& defaultValue =
                                                                        RenderStateConfig{})
{
    const ConfigDocument document = configurationManager.readDocument(Detail::RenderStateDocumentKey);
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

    RenderStateConfig config;
    JsonArrayConst segmentsJson = json[Detail::RenderStateJsonKeys::Segments].as<JsonArrayConst>();
    config.segments.reserve(segmentsJson.size());
    for (JsonVariantConst segmentValue : segmentsJson)
    {
        config.segments.push_back(Detail::parseSegmentRenderStateConfig(segmentValue.as<JsonObjectConst>()));
    }

    return config;
}

[[nodiscard]] inline bool writeRenderStateConfigDocument(ConfigurationManager& configurationManager,
                                                         const RenderStateConfig& config)
{
    JsonDocument jsonDocument;
    JsonObject json = jsonDocument.to<JsonObject>();
    JsonArray segmentsJson = json[Detail::RenderStateJsonKeys::Segments].to<JsonArray>();
    for (const SegmentRenderStateConfig& segment : config.segments)
    {
        JsonObject segmentJson = segmentsJson.add<JsonObject>();
        Detail::writeSegmentRenderStateConfig(segmentJson, segment);
    }

    const size_t contentSize = measureMsgPack(jsonDocument);
    std::vector<uint8_t> content(contentSize);
    const size_t bytesWritten = serializeMsgPack(jsonDocument, content.data(), content.size());
    if (bytesWritten != content.size())
    {
        return false;
    }

    return configurationManager.writeDocument(Detail::RenderStateDocumentKey,
                                              std::span<const uint8_t>(content.data(), content.size()));
}

} // namespace RenderingManagerSerialization

} // namespace PicoLED
