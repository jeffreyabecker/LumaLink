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
#include "util/Json.h"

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
    lumalink::json::spec::field<"outs", lumalink::json::spec::array_of<OutputDefinitionSpec>>>;

using SegmentRunConfigSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"out", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"ps", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"pl", lumalink::json::spec::integer<>>>;

using SegmentDefinitionConfigSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"ttl", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"cur", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"runs", lumalink::json::spec::array_of<SegmentRunConfigSpec>>>;

using SegmentConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segs", lumalink::json::spec::array_of<SegmentDefinitionConfigSpec>>>;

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
                                 lumalink::json::spec::field<"val", render::EffectParameterValueSpec>>;

struct RenderEffectStageConfig
{
    std::string effectId;
    std::vector<RenderEffectParameterConfig> parameters;
    bool enabled = true;

    [[nodiscard]] bool operator==(const RenderEffectStageConfig& other) const = default;
};

using RenderEffectStageConfigSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"eid", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"prm", lumalink::json::spec::array_of<RenderEffectParameterConfigSpec>>,
    lumalink::json::spec::field<"en", lumalink::json::spec::boolean<>>>;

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
    lumalink::json::spec::field<"seg", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"en", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"rm", SegmentRenderModeSpec>,
    lumalink::json::spec::field<"pal", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"pp", lumalink::json::spec::array_of<RenderEffectParameterConfigSpec>>,
    lumalink::json::spec::field<"stg", lumalink::json::spec::array_of<RenderEffectStageConfigSpec>>>;

struct RenderStateConfig
{
    std::vector<SegmentRenderStateConfig> segments;

    [[nodiscard]] bool operator==(const RenderStateConfig& other) const { return segments == other.segments; }
};

using RenderStateConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segs", lumalink::json::spec::array_of<SegmentRenderStateConfigSpec>>>;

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