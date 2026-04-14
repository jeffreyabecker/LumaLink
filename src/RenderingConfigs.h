#pragma once

#include <ArduinoJson.h>
#include <LumaLinkJson.h>

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "EffectRegistration.h"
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

struct SegmentRunConfig
{
    std::string outputKey;
    uint32_t physicalStart = 0;
    uint32_t physicalLength = 0;

     bool operator==(const SegmentRunConfig& other) const = default;
};

struct SegmentDefinitionConfig
{
    std::string title;
    std::string key;
    bool curated = false;
    std::vector<SegmentRunConfig> runs;

     bool operator==(const SegmentDefinitionConfig& other) const = default;
};

struct SegmentConfig
{
    std::vector<SegmentDefinitionConfig> segments;

     bool operator==(const SegmentConfig& other) const = default;
};

namespace
{

inline bool segmentRunRangesOverlap(const uint32_t firstStart, const uint32_t firstLength, const uint32_t secondStart,
                                    const uint32_t secondLength)
{
    const uint64_t firstEnd = static_cast<uint64_t>(firstStart) + firstLength;
    const uint64_t secondEnd = static_cast<uint64_t>(secondStart) + secondLength;
    return static_cast<uint64_t>(firstStart) < secondEnd && static_cast<uint64_t>(secondStart) < firstEnd;
}

inline json::expected_void validateSegmentDefinitionShape(const SegmentDefinitionConfig& definition)
{
    for (std::size_t index = 0; index < definition.runs.size(); ++index)
    {
        const SegmentRunConfig& run = definition.runs[index];
        for (std::size_t previousIndex = 0; previousIndex < index; ++previousIndex)
        {
            const SegmentRunConfig& previous = definition.runs[previousIndex];
            if (previous.outputKey != run.outputKey)
            {
                continue;
            }

            if (segmentRunRangesOverlap(previous.physicalStart, previous.physicalLength, run.physicalStart,
                                        run.physicalLength))
            {
                return std::unexpected(json::error{json::error_code::validation_failed,
                                                   {},
                                                   "segment runs on the same output must not overlap"});
            }
        }
    }

    return {};
}

} // namespace

using SegmentRenderModeSpec = lumalink::json::spec::enum_string<SegmentRenderMode>;

struct OutputsConfig
{
    std::vector<OutputDefinition> outputs;

     bool operator==(const OutputsConfig& other) const = default;
};

using OutputsConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"outputs", lumalink::json::spec::array_of<OutputDefinitionSpec>>>;

using SegmentRunConfigSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<
                                     "outputKey",
                                     lumalink::json::spec::string<
                                         lumalink::json::opts::not_empty<"segment run outputKey is required">>>,
                                 lumalink::json::spec::field<"physicalStart", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<
                                     "physicalLength",
                                     lumalink::json::spec::integer<lumalink::json::opts::min_max_value<
                                         1,
                                         std::numeric_limits<uint32_t>::max(),
                                         "segment run physicalLength must be greater than zero">>>>;

class SegmentDefinitionConfigCodec;

using SegmentDefinitionConfigSchemaSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<
        "title",
        lumalink::json::spec::string<lumalink::json::opts::not_empty<"segment title is required">>>,
    lumalink::json::spec::field<
        "key",
        lumalink::json::spec::string<lumalink::json::opts::not_empty<"segment key is required">>>,
    lumalink::json::spec::field<"curated", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"runs", lumalink::json::spec::array_of<SegmentRunConfigSpec>>>;

using SegmentDefinitionConfigSpec =
    lumalink::json::spec::with_codec<SegmentDefinitionConfigSchemaSpec, SegmentDefinitionConfigCodec>;

class SegmentDefinitionConfigCodec
{
  public:
    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst source, const json::decode_state& state)
    {
        static_assert(std::is_same_v<T, SegmentDefinitionConfig>,
                      "SegmentDefinitionConfigCodec only supports SegmentDefinitionConfig");

        auto decoded = json::decoder<InnerSpec, T>::decode(source, state);
        if (!decoded.has_value())
        {
            return decoded;
        }

        const auto validation = validateSegmentDefinitionShape(*decoded);
        if (!validation.has_value())
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(validation.error().code,
                                                                       state.context,
                                                                       validation.error().message));
        }

        return decoded;
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state& state)
    {
        static_assert(std::is_same_v<T, SegmentDefinitionConfig>,
                      "SegmentDefinitionConfigCodec only supports SegmentDefinitionConfig");

        const auto validation = validateSegmentDefinitionShape(value);
        if (!validation.has_value())
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(validation.error().code,
                                                                       state.context,
                                                                       validation.error().message));
        }

        return json::encoder<InnerSpec, T>::encode(value, destination, state);
    }
};

using SegmentConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segments", lumalink::json::spec::array_of<SegmentDefinitionConfigSpec>>>;

using RenderStateConfigParameterValue = render::EffectParameterValue;

struct RenderEffectParameterConfig
{
    std::string id;
    RenderStateConfigParameterValue value = int32_t{0};

     bool operator==(const RenderEffectParameterConfig& other) const = default;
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

     bool operator==(const RenderEffectStageConfig& other) const = default;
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

     bool operator==(const SegmentRenderStateConfig& other) const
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

     bool operator==(const RenderStateConfig& other) const { return segments == other.segments; }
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