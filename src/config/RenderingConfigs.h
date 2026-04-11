#pragma once

#include <ArduinoJson.h>
#include <LumaLinkJson.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "kernel/EffectRegistration.h"
#include "module/OutputTypeDescriptor.h"
#include "render/BaseEffect.h"
#include "render/RenderStateTypes.h"

template <> struct lumalink::json::traits::enum_strings<lumalink::SegmentRenderMode>
{
    static constexpr std::array<lumalink::json::traits::enum_mapping_entry<lumalink::SegmentRenderMode>, 3> values{ {
        {"off", lumalink::SegmentRenderMode::Off},
        {"effect", lumalink::SegmentRenderMode::Effect},
        {"external", lumalink::SegmentRenderMode::External},
    } };
};

namespace lumalink
{

using SegmentRenderModeSpec = lumalink::json::spec::enum_string<SegmentRenderMode>;

struct OutputsConfig
{
    std::vector<OutputDefinition> outputs;

    [[nodiscard]] bool operator==(const OutputsConfig& other) const = default;
};

using OutputsConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"outputs", lumalink::json::spec::array_of<OutputDefinitionSpec>>>;

using SegmentRunConfigSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"outputKey", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"physicalStart", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"physicalLength", lumalink::json::spec::integer<>>>;

using SegmentDefinitionConfigSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"title", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"key", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"curated", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"runs", lumalink::json::spec::array_of<SegmentRunConfigSpec>>>;

using SegmentConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segments", lumalink::json::spec::array_of<SegmentDefinitionConfigSpec>>>;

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

using RenderEffectParameterConfigSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"value", render::EffectParameterValueSpec>>;

struct RenderEffectStageConfig
{
    std::string effectId;
    std::vector<RenderEffectParameterConfig> parameters;
    bool enabled = true;

    [[nodiscard]] bool operator==(const RenderEffectStageConfig& other) const = default;
};

using RenderEffectStageConfigSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"effectId", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"parameters", lumalink::json::spec::array_of<RenderEffectParameterConfigSpec>>,
    lumalink::json::spec::field<"enabled", lumalink::json::spec::boolean<>>>;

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

using SegmentRenderStateConfigSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segmentKey", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"enabled", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"renderMode", SegmentRenderModeSpec>,
    lumalink::json::spec::field<"paletteSource", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"paletteParameters", lumalink::json::spec::array_of<RenderEffectParameterConfigSpec>>,
    lumalink::json::spec::field<"effectStages", lumalink::json::spec::array_of<RenderEffectStageConfigSpec>>>;

struct RenderStateConfig
{
    std::vector<SegmentRenderStateConfig> segments;

    [[nodiscard]] bool operator==(const RenderStateConfig& other) const { return segments == other.segments; }
};

using RenderStateConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segments", lumalink::json::spec::array_of<SegmentRenderStateConfigSpec>>>;

} // namespace lumalink

namespace lumalink::json
{

template <> struct traits::object_fields<lumalink::OutputsConfig>
{
    static constexpr auto members = std::make_tuple(&lumalink::OutputsConfig::outputs);
};

template <> struct traits::object_fields<lumalink::SegmentConfig>
{
    static constexpr auto members = std::make_tuple(&lumalink::SegmentConfig::segments);
};

template <> struct traits::object_fields<lumalink::RenderStateConfig>
{
    static constexpr auto members = std::make_tuple(&lumalink::RenderStateConfig::segments);
};

} // namespace lumalink::json