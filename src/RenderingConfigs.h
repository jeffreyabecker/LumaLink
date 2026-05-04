#pragma once

#include <ArduinoJson.h>
#include <LumaLinkJson.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "OutputDefinition.h"
#include "modules/effects_core/firmware/CatalogTypes.h"
#include "SegmentsDefinition.h"
#include "render/BaseEffect.h"
#include "render/JsonObjectDocument.h"
#include "render/SegmentRenderMode.h"

namespace lumalink
{

using SegmentRenderModeSpec = lumalink::json::spec::enum_string<
    SegmentRenderMode,
    lumalink::json::spec::enum_values<
        lumalink::json::spec::enum_value<SegmentRenderMode::Off, "off", lumalink::json::schema_meta::title<"Off">>,
        lumalink::json::spec::enum_value<SegmentRenderMode::Effect, "effect",
                                         lumalink::json::schema_meta::title<"Effect">>,
        lumalink::json::spec::enum_value<SegmentRenderMode::External, "external",
                                         lumalink::json::schema_meta::title<"External">>>>;

struct EffectStage
{
    std::string effectId{};
    JsonDocument parameterValues = render::makeEmptyJsonObjectDocument();
    bool enabled = true;

    bool operator==(const EffectStage& other) const
    {
        return effectId == other.effectId && enabled == other.enabled &&
               render::jsonDocumentEquals(parameterValues, other.parameterValues);
    }
};

struct SegmentRendering
{
    std::string segmentKey{};
    bool enabled = true;
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    std::string paletteSource{};
    JsonDocument paletteParameters = render::makeEmptyJsonObjectDocument();
    std::vector<EffectStage> effectStages{};

    bool operator==(const SegmentRendering& other) const
    {
        return segmentKey == other.segmentKey && enabled == other.enabled && renderMode == other.renderMode &&
               paletteSource == other.paletteSource &&
               render::jsonDocumentEquals(paletteParameters, other.paletteParameters) &&
               effectStages == other.effectStages;
    }
};

inline EffectStage
makeConfiguredRenderEffectStage(std::string effectId = {},
                                JsonDocument parameterValues = render::makeEmptyJsonObjectDocument(),
                                const bool enabled = true)
{
    EffectStage stage;
    stage.effectId = std::move(effectId);
    stage.parameterValues = std::move(parameterValues);
    stage.enabled = enabled;
    return stage;
}

inline json::expected<JsonDocument> decodeJsonObjectDocument(const JsonVariantConst source, const char* errorMessage)
{
    if (source.isNull())
    {
        return render::makeEmptyJsonObjectDocument();
    }

    if (!source.is<JsonObjectConst>())
    {
        return std::unexpected(json::error{.code = json::error_code::unexpected_type, .message = errorMessage});
    }

    return render::cloneJsonObjectDocument(source.as<JsonObjectConst>());
}

inline json::expected<JsonVariantConst> requireJsonField(const JsonObjectConst object, const char* fieldName)
{
    const JsonVariantConst value = object[fieldName];
    if (value.isUnbound())
    {
        return std::unexpected(
            json::error{.code = json::error_code::validation_failed, .message = std::string("missing field: ") + fieldName});
    }

    return json::expected<JsonVariantConst>(value);
}

inline void encodeJsonObjectDocument(const JsonDocument& value, JsonVariant destination)
{
    const JsonVariantConst objectValue = value.template as<JsonVariantConst>();
    if (objectValue.is<JsonObjectConst>())
    {
        destination.set(objectValue);
    }
    else
    {
        destination.to<JsonObject>();
    }
}

using EffectStageSchemaSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"effectId", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"parameterValues", lumalink::json::spec::any<>>,
                                 lumalink::json::spec::field<"enabled", lumalink::json::spec::boolean<>>>;

class EffectStageCodec
{
  public:
    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst source, const json::decode_state&)
    {
        static_assert(std::is_same_v<T, EffectStage>,
                      "EffectStageCodec only supports EffectStage");

        if (!source.is<JsonObjectConst>())
        {
            return std::unexpected(
                json::error{.code = json::error_code::unexpected_type, .message = "expected object"});
        }

        const JsonObjectConst object = source.as<JsonObjectConst>();
        const auto effectId = requireJsonField(object, "effectId");
        if (!effectId.has_value())
        {
            return std::unexpected(effectId.error());
        }

        const auto parameterValuesField = requireJsonField(object, "parameterValues");
        if (!parameterValuesField.has_value())
        {
            return std::unexpected(parameterValuesField.error());
        }

        EffectStage entry;
        const char* effectIdValue = effectId->as<const char*>();
        entry.effectId = effectIdValue != nullptr ? effectIdValue : "";
        entry.enabled = object["enabled"] | true;

        const auto parameterValues =
            decodeJsonObjectDocument(*parameterValuesField, "expected parameterValues object");
        if (!parameterValues.has_value())
        {
            return std::unexpected(parameterValues.error());
        }
        entry.parameterValues = *parameterValues;

        return entry;
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state&)
    {
        static_assert(std::is_same_v<T, EffectStage>,
                      "EffectStageCodec only supports EffectStage");

        JsonObject object = destination.is<JsonObject>() ? destination.as<JsonObject>() : destination.to<JsonObject>();
        object["effectId"] = value.effectId;
        object["enabled"] = value.enabled;

        encodeJsonObjectDocument(value.parameterValues, object["parameterValues"]);

        return {};
    }

    template <typename InnerSpec> static json::expected_void emit_schema(JsonVariant destination)
    {
        return lumalink::json::generate_schema<InnerSpec>(destination);
    }
};

using EffectStageSpec =
    lumalink::json::spec::with_codec<EffectStageSchemaSpec, EffectStageCodec>;

using RenderSegmentStateSchemaSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segmentKey", IdSpec>,
    lumalink::json::spec::field<"enabled", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"renderMode", SegmentRenderModeSpec>,
    lumalink::json::spec::field<"paletteSource", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"paletteParameters", lumalink::json::spec::any<>>,
    lumalink::json::spec::field<"effectStages", lumalink::json::spec::array_of<EffectStageSpec>>>;

class RenderSegmentStateCodec
{
  public:
    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst source, const json::decode_state&)
    {
        static_assert(std::is_same_v<T, SegmentRendering>,
                      "RenderSegmentStateCodec only supports RenderSegmentState");

        if (!source.is<JsonObjectConst>())
        {
            return std::unexpected(
                json::error{.code = json::error_code::unexpected_type, .message = "expected object"});
        }

        const JsonObjectConst object = source.as<JsonObjectConst>();
        const auto segmentKey = requireJsonField(object, "segmentKey");
        if (!segmentKey.has_value())
        {
            return std::unexpected(segmentKey.error());
        }

        const auto renderModeValue = requireJsonField(object, "renderMode");
        if (!renderModeValue.has_value())
        {
            return std::unexpected(renderModeValue.error());
        }

        const auto paletteSource = requireJsonField(object, "paletteSource");
        if (!paletteSource.has_value())
        {
            return std::unexpected(paletteSource.error());
        }

        const auto paletteParametersField = requireJsonField(object, "paletteParameters");
        if (!paletteParametersField.has_value())
        {
            return std::unexpected(paletteParametersField.error());
        }

        const auto effectStagesField = requireJsonField(object, "effectStages");
        if (!effectStagesField.has_value())
        {
            return std::unexpected(effectStagesField.error());
        }

        SegmentRendering entry;
    const char* segmentKeyValue = segmentKey->as<const char*>();
    entry.segmentKey = segmentKeyValue != nullptr ? segmentKeyValue : "";
        entry.enabled = object["enabled"] | true;

        const auto renderMode = lumalink::json::deserialize<SegmentRenderMode, SegmentRenderModeSpec>(
            *renderModeValue);
        if (!renderMode.has_value())
        {
            return std::unexpected(renderMode.error());
        }
        entry.renderMode = *renderMode;

        const char* paletteSourceValue = paletteSource->as<const char*>();
        entry.paletteSource = paletteSourceValue != nullptr ? paletteSourceValue : "";

        const auto paletteParameters =
            decodeJsonObjectDocument(*paletteParametersField, "expected paletteParameters object");
        if (!paletteParameters.has_value())
        {
            return std::unexpected(paletteParameters.error());
        }
        entry.paletteParameters = *paletteParameters;

        if (!effectStagesField->is<JsonArrayConst>())
        {
            return std::unexpected(
                json::error{.code = json::error_code::unexpected_type, .message = "expected effectStages array"});
        }

        for (const JsonVariantConst stageValue : effectStagesField->as<JsonArrayConst>())
        {
            const auto stage =
                lumalink::json::deserialize<EffectStage, EffectStageSpec>(stageValue);
            if (!stage.has_value())
            {
                return std::unexpected(stage.error());
            }

            entry.effectStages.push_back(std::move(*stage));
        }

        return entry;
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state&)
    {
        static_assert(std::is_same_v<T, SegmentRendering>,
                      "ConfiguredRenderSegmentStateCodec only supports ConfiguredRenderSegmentState");

        JsonObject object = destination.is<JsonObject>() ? destination.as<JsonObject>() : destination.to<JsonObject>();
        object["segmentKey"] = value.segmentKey;
        object["enabled"] = value.enabled;

        const auto renderMode =
            lumalink::json::serialize<SegmentRenderModeSpec>(value.renderMode, object["renderMode"]);
        if (!renderMode.has_value())
        {
            return std::unexpected(renderMode.error());
        }

        object["paletteSource"] = value.paletteSource;

        encodeJsonObjectDocument(value.paletteParameters, object["paletteParameters"]);

        JsonArray effectStages = object["effectStages"].to<JsonArray>();
        for (const EffectStage& effectStage : value.effectStages)
        {
            JsonVariant stageDestination = effectStages.add<JsonVariant>();
            const auto encodedStage =
                lumalink::json::serialize<EffectStageSpec>(effectStage, stageDestination);
            if (!encodedStage.has_value())
            {
                return std::unexpected(encodedStage.error());
            }
        }

        return {};
    }

    template <typename InnerSpec> static json::expected_void emit_schema(JsonVariant destination)
    {
        return lumalink::json::generate_schema<RenderSegmentStateSchemaSpec>(destination);
    }
};

using ConfiguredRenderSegmentStateSpec =
    lumalink::json::spec::with_codec<RenderSegmentStateSchemaSpec, RenderSegmentStateCodec>;

struct RenderStateConfig
{
    std::vector<SegmentRendering> segments;

    bool operator==(const RenderStateConfig& other) const { return segments == other.segments; }
};

using RenderStateConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segments", lumalink::json::spec::array_of<ConfiguredRenderSegmentStateSpec>>>;

} // namespace lumalink
