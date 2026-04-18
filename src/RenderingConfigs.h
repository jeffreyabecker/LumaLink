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

#include "modules/effects_core/firmware/CatalogTypes.h"
#include "IdSpec.h"
#include "module/OutputTypeSpecs.h"
#include "render/BaseEffect.h"
#include "render/JsonObjectDocument.h"
#include "render/SegmentRenderMode.h"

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
                return std::unexpected(json::error{
                    json::error_code::validation_failed, {}, "segment runs on the same output must not overlap"});
            }
        }
    }

    return {};
}

} // namespace

using SegmentRenderModeSpec = lumalink::json::spec::enum_string<
    SegmentRenderMode,
    lumalink::json::spec::enum_values<
        lumalink::json::spec::enum_value<SegmentRenderMode::Off, "off", lumalink::json::schema_meta::title<"Off">>,
        lumalink::json::spec::enum_value<SegmentRenderMode::Effect, "effect",
                                         lumalink::json::schema_meta::title<"Effect">>,
        lumalink::json::spec::enum_value<SegmentRenderMode::External, "external",
                                         lumalink::json::schema_meta::title<"External">>>>;

struct ConfiguredRenderEffectStage
{
    std::string requestedEffectId{};
    JsonDocument parameterValues = render::makeEmptyJsonObjectDocument();
    bool enabled = true;

    bool operator==(const ConfiguredRenderEffectStage& other) const
    {
        return requestedEffectId == other.requestedEffectId && enabled == other.enabled &&
               render::jsonDocumentEquals(parameterValues, other.parameterValues);
    }
};

struct ConfiguredRenderSegmentState
{
    std::string segmentKey{};
    bool enabled = true;
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    std::string paletteSource{};
    JsonDocument paletteParameters = render::makeEmptyJsonObjectDocument();
    std::vector<ConfiguredRenderEffectStage> effectStages{};

    bool operator==(const ConfiguredRenderSegmentState& other) const
    {
        return segmentKey == other.segmentKey && enabled == other.enabled && renderMode == other.renderMode &&
               paletteSource == other.paletteSource &&
               render::jsonDocumentEquals(paletteParameters, other.paletteParameters) &&
               effectStages == other.effectStages;
    }
};

inline ConfiguredRenderEffectStage
makeConfiguredRenderEffectStage(std::string requestedEffectId = {},
                                JsonDocument parameterValues = render::makeEmptyJsonObjectDocument(),
                                const bool enabled = true)
{
    ConfiguredRenderEffectStage stage;
    stage.requestedEffectId = std::move(requestedEffectId);
    stage.parameterValues = std::move(parameterValues);
    stage.enabled = enabled;
    return stage;
}

struct OutputsConfig
{
    std::vector<OutputDefinition> outputs;

    bool operator==(const OutputsConfig& other) const = default;
};

using OutputsConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"outputs", lumalink::json::spec::array_of<OutputDefinitionSpec>>>;

using SegmentRunConfigSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"outputKey", IdSpec>,
    lumalink::json::spec::field<"physicalStart", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"physicalLength", lumalink::json::spec::integer<lumalink::json::opts::min_max_value<
                                                      1, std::numeric_limits<uint32_t>::max(),
                                                      "segment run physicalLength must be greater than zero">>>>;

class SegmentDefinitionConfigCodec;

using SegmentDefinitionConfigSchemaSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<
        "title", lumalink::json::spec::string<lumalink::json::opts::not_empty<"segment title is required">>>,
    lumalink::json::spec::field<"key", IdSpec>, lumalink::json::spec::field<"curated", lumalink::json::spec::boolean<>>,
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
            return std::unexpected(json::detail::make_error<InnerSpec>(validation.error().code, state.context,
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
            return std::unexpected(json::detail::make_error<InnerSpec>(validation.error().code, state.context,
                                                                       validation.error().message));
        }

        return json::encoder<InnerSpec, T>::encode(value, destination, state);
    }
};

using SegmentConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segments", lumalink::json::spec::array_of<SegmentDefinitionConfigSpec>>>;

struct RenderPaletteParameterConfig
{
    JsonDocument values = render::makeEmptyJsonObjectDocument();

    bool operator==(const RenderPaletteParameterConfig& other) const
    {
        return render::jsonDocumentEquals(values, other.values);
    }
};

class RenderPaletteParameterConfigCodec
{
  public:
    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst source, const json::decode_state&)
    {
        static_assert(std::is_same_v<T, RenderPaletteParameterConfig>,
                      "RenderPaletteParameterConfigCodec only supports RenderPaletteParameterConfig");

        RenderPaletteParameterConfig entry;
        if (source.isNull())
        {
            return entry;
        }

        if (!source.is<JsonObjectConst>())
        {
            return std::unexpected(
                json::error{.code = json::error_code::unexpected_type, .message = "expected paletteParameters object"});
        }

        entry.values = render::cloneJsonObjectDocument(source.as<JsonObjectConst>());
        return entry;
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state&)
    {
        static_assert(std::is_same_v<T, RenderPaletteParameterConfig>,
                      "RenderPaletteParameterConfigCodec only supports RenderPaletteParameterConfig");

        const JsonVariantConst parameters = value.values.template as<JsonVariantConst>();
        if (parameters.is<JsonObjectConst>())
        {
            destination.set(parameters);
        }
        else
        {
            destination.to<JsonObject>();
        }

        return {};
    }

    template <typename InnerSpec> static json::expected_void emit_schema(JsonVariant destination)
    {
        JsonObject schema = destination.to<JsonObject>();
        schema["type"] = "object";
        schema["description"] = "JSON object carrying authored palette parameter values.";
        return {};
    }
};

using RenderPaletteParameterConfigSpec =
    lumalink::json::spec::with_codec<lumalink::json::spec::any<>, RenderPaletteParameterConfigCodec>;

struct RenderEffectStageConfig
{
    std::string effectId;
    JsonDocument parameters = render::makeEmptyJsonObjectDocument();
    bool enabled = true;

    bool operator==(const RenderEffectStageConfig& other) const
    {
        return effectId == other.effectId && enabled == other.enabled &&
               render::jsonDocumentEquals(parameters, other.parameters);
    }
};

using RenderEffectStageConfigSchemaSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"effectId", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"parameters", lumalink::json::spec::any<>>,
                                 lumalink::json::spec::field<"enabled", lumalink::json::spec::boolean<>>>;

class RenderEffectStageConfigCodec
{
  public:
    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst source, const json::decode_state&)
    {
        static_assert(std::is_same_v<T, RenderEffectStageConfig>,
                      "RenderEffectStageConfigCodec only supports RenderEffectStageConfig");

        if (!source.is<JsonObjectConst>())
        {
            return std::unexpected(
                json::error{.code = json::error_code::unexpected_type, .message = "expected object"});
        }

        const JsonObjectConst object = source.as<JsonObjectConst>();
        RenderEffectStageConfig entry;
        entry.effectId = std::string(object["effectId"] | "");
        entry.enabled = object["enabled"] | true;

        const JsonVariantConst parameters = object["parameters"];
        if (!parameters.isNull())
        {
            if (!parameters.is<JsonObjectConst>())
            {
                return std::unexpected(
                    json::error{.code = json::error_code::unexpected_type, .message = "expected parameters object"});
            }

            entry.parameters = render::cloneJsonObjectDocument(parameters.as<JsonObjectConst>());
        }

        return entry;
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state&)
    {
        static_assert(std::is_same_v<T, RenderEffectStageConfig>,
                      "RenderEffectStageConfigCodec only supports RenderEffectStageConfig");

        JsonObject object = destination.is<JsonObject>() ? destination.as<JsonObject>() : destination.to<JsonObject>();
        object["effectId"] = value.effectId;
        object["enabled"] = value.enabled;

        const JsonVariantConst parameters = value.parameters.template as<JsonVariantConst>();
        if (parameters.is<JsonObjectConst>())
        {
            object["parameters"].set(parameters);
        }
        else
        {
            object["parameters"] = JsonObject();
        }

        return {};
    }

    template <typename InnerSpec> static json::expected_void emit_schema(JsonVariant destination)
    {
        return lumalink::json::generate_schema<InnerSpec>(destination);
    }
};

using RenderEffectStageConfigSpec =
    lumalink::json::spec::with_codec<RenderEffectStageConfigSchemaSpec, RenderEffectStageConfigCodec>;

struct SegmentRenderStateConfig
{
    std::string segmentKey;
    bool enabled = true;
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    std::string paletteSource{};
    RenderPaletteParameterConfig paletteParameters;
    std::vector<RenderEffectStageConfig> effectStages;

    bool operator==(const SegmentRenderStateConfig& other) const
    {
        return segmentKey == other.segmentKey && enabled == other.enabled && renderMode == other.renderMode &&
               paletteSource == other.paletteSource && paletteParameters == other.paletteParameters &&
               effectStages == other.effectStages;
    }
};

using SegmentRenderStateConfigSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segmentKey", IdSpec>,
    lumalink::json::spec::field<"enabled", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"renderMode", SegmentRenderModeSpec>,
    lumalink::json::spec::field<"paletteSource", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"paletteParameters", RenderPaletteParameterConfigSpec>,
    lumalink::json::spec::field<"effectStages", lumalink::json::spec::array_of<RenderEffectStageConfigSpec>>>;

struct RenderStateConfig
{
    std::vector<SegmentRenderStateConfig> segments;

    bool operator==(const RenderStateConfig& other) const { return segments == other.segments; }
};

using RenderStateConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segments", lumalink::json::spec::array_of<SegmentRenderStateConfigSpec>>>;

} // namespace lumalink
