#pragma once

#include <ArduinoJson.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "render/BaseEffect.h"
#include "render/RenderStateTypes.h"

namespace lumalink
{

struct OutputDefinition
{
    JsonDocument document{};

    OutputDefinition() = default;

    explicit OutputDefinition(JsonDocument documentValue) : document(std::move(documentValue)) {}

    explicit OutputDefinition(const JsonObjectConst json) { document.set(json); }

    OutputDefinition(const OutputDefinition& other) { document.set(other.document.as<JsonVariantConst>()); }

    OutputDefinition& operator=(const OutputDefinition& other)
    {
        if (this != &other)
        {
            document.clear();
            document.set(other.document.as<JsonVariantConst>());
        }

        return *this;
    }

    OutputDefinition(OutputDefinition&&) noexcept = default;
    OutputDefinition& operator=(OutputDefinition&&) noexcept = default;
};

struct OutputsConfig
{
    std::vector<OutputDefinition> outputs;
};

struct SegmentRunConfig
{
    std::string outputKey;
    uint32_t physicalStart = 0;
    uint32_t physicalLength = 0;

    [[nodiscard]] bool operator==(const SegmentRunConfig& other) const = default;
};

struct SegmentDefinitionConfig
{
    std::string title;
    std::string key;
    bool curated = false;
    std::vector<SegmentRunConfig> runs;

    [[nodiscard]] bool operator==(const SegmentDefinitionConfig& other) const = default;
};

struct SegmentConfig
{
    std::vector<SegmentDefinitionConfig> segments;

    [[nodiscard]] bool operator==(const SegmentConfig& other) const = default;
};

using RenderStateConfigParameterValue = render::EffectParameterValue;

struct RenderEffectParameterConfig
{
    std::string id;
    RenderStateConfigParameterValue value = int32_t{0};

    [[nodiscard]] bool operator==(const RenderEffectParameterConfig& other) const = default;
};

using RenderPaletteParameterConfig = RenderEffectParameterConfig;

struct RenderEffectStageConfig
{
    std::string effectId;
    std::vector<RenderEffectParameterConfig> parameters;
    bool enabled = true;

    [[nodiscard]] bool operator==(const RenderEffectStageConfig& other) const = default;
};

struct SegmentRenderStateConfig
{
    std::string segmentKey;
    bool enabled = true;
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    std::string paletteSource{};
    std::vector<RenderPaletteParameterConfig> paletteParameters;
    std::vector<RenderEffectStageConfig> effectStages;

    [[nodiscard]] bool operator==(const SegmentRenderStateConfig& other) const
    {
        return segmentKey == other.segmentKey && enabled == other.enabled && renderMode == other.renderMode &&
               paletteSource == other.paletteSource && paletteParameters == other.paletteParameters &&
               effectStages == other.effectStages;
    }
};

struct RenderStateConfig
{
    std::vector<SegmentRenderStateConfig> segments;

    [[nodiscard]] bool operator==(const RenderStateConfig& other) const { return segments == other.segments; }
};

} // namespace lumalink