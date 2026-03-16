#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "ColorTypes.h"
#include "config/RenderingConfigs.h"
#include "kernel/RenderingManagerSerialization.h"
#include "render/PaletteDefinitions.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

struct OutputsConfigReadModel
{
    OutputsConfig outputsConfig;
};

struct SegmentConfigReadModel
{
    SegmentConfig segmentConfig;
};

struct RenderStateConfigReadModel
{
    RenderStateConfig renderStateConfig;
};

struct GetOutputsConfigQuery
{
    static constexpr std::string_view TypeKey = "query.rendering.outputs";
};

struct GetSegmentConfigQuery
{
    static constexpr std::string_view TypeKey = "query.rendering.segments";
};

struct GetRenderStateConfigQuery
{
    static constexpr std::string_view TypeKey = "query.rendering.state";
};

struct ReplaceOutputsConfigCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.outputs.replace";

    OutputsConfig outputsConfig;
};

struct ReplaceSegmentConfigCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segments.replace";

    SegmentConfig segmentConfig;
};

struct ReplaceRenderStateConfigCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.state.replace";

    RenderStateConfig renderStateConfig;
};

struct SetSegmentRenderModeCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.render-mode.set";

    std::string segmentKey;
    std::string renderMode = std::string(SegmentRenderModeEffect);
};

struct SetSegmentPaletteCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.palette.set";

    std::string segmentKey;
    std::string paletteSource;
    std::vector<RenderPaletteParameterConfig> paletteParameters;
};

struct SetSegmentEffectCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.effect.set";

    std::string segmentKey;
    std::string effectId;
    std::vector<RenderEffectParameterConfig> effectParameters;
};

struct ReplaceSegmentEffectStagesCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.effects.replace";

    std::string segmentKey;
    std::vector<RenderEffectStageConfig> effectStages;
};

struct SetSegmentOverlayCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.overlay.set";

    std::string segmentKey;
    std::string overlayId;
    std::vector<RenderEffectParameterConfig> overlayParameters;
};

struct SetSegmentDisplayCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.display.set";

    std::string segmentKey;
    std::vector<Color> colors;
};

} // namespace RenderingControl

} // namespace PicoLED

namespace PicoLED
{

namespace RenderingControl::Detail
{

[[nodiscard]] inline JsonValidationResult invalidPayload(std::string message)
{
    return JsonValidationResult::failure("CTL_PAYLOAD_INVALID", std::move(message));
}

[[nodiscard]] inline JsonValidationResult requireObjectField(const JsonObjectConst& json, const char* key,
                                                             const char* message)
{
    if (!json[key].is<JsonObjectConst>())
    {
        return invalidPayload(message);
    }

    return JsonValidationResult::success();
}

[[nodiscard]] inline JsonValidationResult requireStringField(const JsonObjectConst& json, const char* key,
                                                             const char* message)
{
    if (!json[key].is<const char*>())
    {
        return invalidPayload(message);
    }

    return JsonValidationResult::success();
}

[[nodiscard]] inline JsonValidationResult requireArrayField(const JsonObjectConst& json, const char* key,
                                                            const char* message)
{
    if (!json[key].is<JsonArrayConst>())
    {
        return invalidPayload(message);
    }

    return JsonValidationResult::success();
}

template <typename TWrapped>
[[nodiscard]] inline TWrapped parseWrappedObject(const JsonObjectConst& json, const char* key)
{
    return PicoLED::fromJsonObject<TWrapped>(json[key].as<JsonObjectConst>());
}

template <typename TWrapped> inline void writeWrappedObject(JsonObject& json, const char* key, const TWrapped& value)
{
    JsonObject wrappedJson = json[key].to<JsonObject>();
    JsonDocument wrappedDocument = PicoLED::toJsonDocument(value);
    wrappedJson.set(wrappedDocument.as<JsonObjectConst>());
}

template <typename TItem>
[[nodiscard]] inline std::vector<TItem> parseObjectArray(const JsonObjectConst& json, const char* key)
{
    std::vector<TItem> items;
    JsonArrayConst itemsJson = json[key].as<JsonArrayConst>();
    items.reserve(itemsJson.size());
    for (JsonVariantConst itemValue : itemsJson)
    {
        items.push_back(PicoLED::fromJsonObject<TItem>(itemValue.as<JsonObjectConst>()));
    }

    return items;
}

template <typename TItem> inline void writeObjectArray(JsonObject& json, const char* key, const std::vector<TItem>& items)
{
    JsonArray itemsJson = json[key].to<JsonArray>();
    for (const TItem& item : items)
    {
        JsonDocument itemDocument = PicoLED::toJsonDocument(item);
        itemsJson.add(itemDocument.as<JsonObjectConst>());
    }
}

template <typename TQuery> [[nodiscard]] inline TQuery parseEmptyQuery(const JsonObjectConst& json)
{
    (void)json;
    return TQuery{};
}

[[nodiscard]] inline JsonDocument writeEmptyObject()
{
    JsonDocument document;
    document.to<JsonObject>();
    return document;
}

[[nodiscard]] inline uint16_t readColorComponent(const JsonObjectConst& json, const char* lowerKey,
                                                 const char* upperKey)
{
    return static_cast<uint16_t>(json[lowerKey] | json[upperKey] | 0);
}

[[nodiscard]] inline Color readColor(const JsonObjectConst& json)
{
    return Color{readColorComponent(json, "r", "R"), readColorComponent(json, "g", "G"),
                 readColorComponent(json, "b", "B"), readColorComponent(json, "c", "C"),
                 readColorComponent(json, "w", "W")};
}

inline void writeColor(JsonObject& json, const Color& color)
{
    json["r"] = color['R'];
    json["g"] = color['G'];
    json["b"] = color['B'];
    json["c"] = color['C'];
    json["w"] = color['W'];
}

} // namespace RenderingControl::Detail

template <> struct JsonContractTraits<RenderingControl::OutputsConfigReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["outputsConfig"],"properties":{"outputsConfig":{"type":"object"}}})json";

    [[nodiscard]] static RenderingControl::OutputsConfigReadModel fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::OutputsConfigReadModel model;
        model.outputsConfig = RenderingControl::Detail::parseWrappedObject<OutputsConfig>(json, "outputsConfig");
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::OutputsConfigReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingControl::Detail::writeWrappedObject(json, "outputsConfig", model.outputsConfig);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::SegmentConfigReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentConfig"],"properties":{"segmentConfig":{"type":"object"}}})json";

    [[nodiscard]] static RenderingControl::SegmentConfigReadModel fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SegmentConfigReadModel model;
        model.segmentConfig = RenderingControl::Detail::parseWrappedObject<SegmentConfig>(json, "segmentConfig");
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SegmentConfigReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingControl::Detail::writeWrappedObject(json, "segmentConfig", model.segmentConfig);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::RenderStateConfigReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["renderStateConfig"],"properties":{"renderStateConfig":{"type":"object"}}})json";

    [[nodiscard]] static RenderingControl::RenderStateConfigReadModel fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::RenderStateConfigReadModel model;
        model.renderStateConfig = RenderingControl::Detail::parseWrappedObject<RenderStateConfig>(json, "renderStateConfig");
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::RenderStateConfigReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingControl::Detail::writeWrappedObject(json, "renderStateConfig", model.renderStateConfig);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::GetOutputsConfigQuery>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return JsonValidationResult::success();
    }
    [[nodiscard]] static RenderingControl::GetOutputsConfigQuery fromJsonObject(const JsonObjectConst& json)
    {
        return RenderingControl::Detail::parseEmptyQuery<RenderingControl::GetOutputsConfigQuery>(json);
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::GetOutputsConfigQuery& query)
    {
        (void)query;
        return RenderingControl::Detail::writeEmptyObject();
    }
};

template <> struct JsonContractTraits<RenderingControl::GetSegmentConfigQuery>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return JsonValidationResult::success();
    }
    [[nodiscard]] static RenderingControl::GetSegmentConfigQuery fromJsonObject(const JsonObjectConst& json)
    {
        return RenderingControl::Detail::parseEmptyQuery<RenderingControl::GetSegmentConfigQuery>(json);
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::GetSegmentConfigQuery& query)
    {
        (void)query;
        return RenderingControl::Detail::writeEmptyObject();
    }
};

template <> struct JsonContractTraits<RenderingControl::GetRenderStateConfigQuery>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return JsonValidationResult::success();
    }
    [[nodiscard]] static RenderingControl::GetRenderStateConfigQuery fromJsonObject(const JsonObjectConst& json)
    {
        return RenderingControl::Detail::parseEmptyQuery<RenderingControl::GetRenderStateConfigQuery>(json);
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::GetRenderStateConfigQuery& query)
    {
        (void)query;
        return RenderingControl::Detail::writeEmptyObject();
    }
};

template <> struct JsonContractTraits<RenderingControl::ReplaceOutputsConfigCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["outputsConfig"],"properties":{"outputsConfig":{"type":"object"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return RenderingControl::Detail::requireObjectField(json, "outputsConfig",
                                                            "Field 'outputsConfig' must be a JSON object");
    }
    [[nodiscard]] static RenderingControl::ReplaceOutputsConfigCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::ReplaceOutputsConfigCommand command;
        command.outputsConfig = RenderingControl::Detail::parseWrappedObject<OutputsConfig>(json, "outputsConfig");
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::ReplaceOutputsConfigCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingControl::Detail::writeWrappedObject(json, "outputsConfig", command.outputsConfig);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::ReplaceSegmentConfigCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentConfig"],"properties":{"segmentConfig":{"type":"object"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return RenderingControl::Detail::requireObjectField(json, "segmentConfig",
                                                            "Field 'segmentConfig' must be a JSON object");
    }
    [[nodiscard]] static RenderingControl::ReplaceSegmentConfigCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::ReplaceSegmentConfigCommand command;
        command.segmentConfig = RenderingControl::Detail::parseWrappedObject<SegmentConfig>(json, "segmentConfig");
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::ReplaceSegmentConfigCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingControl::Detail::writeWrappedObject(json, "segmentConfig", command.segmentConfig);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::ReplaceRenderStateConfigCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["renderStateConfig"],"properties":{"renderStateConfig":{"type":"object"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return RenderingControl::Detail::requireObjectField(json, "renderStateConfig",
                                                            "Field 'renderStateConfig' must be a JSON object");
    }
    [[nodiscard]] static RenderingControl::ReplaceRenderStateConfigCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::ReplaceRenderStateConfigCommand command;
        command.renderStateConfig = RenderingControl::Detail::parseWrappedObject<RenderStateConfig>(
            json, "renderStateConfig");
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::ReplaceRenderStateConfigCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingControl::Detail::writeWrappedObject(json, "renderStateConfig", command.renderStateConfig);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentRenderModeCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","renderMode"],"properties":{"segmentKey":{"type":"string"},"renderMode":{"type":"string","enum":["off","effect","external"]}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            RenderingControl::Detail::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        result = RenderingControl::Detail::requireStringField(json, "renderMode",
                                                              "Field 'renderMode' must be a string");
        if (!result.ok)
        {
            return result;
        }

        SegmentRenderMode renderMode = SegmentRenderMode::Effect;
        if (!tryParseSegmentRenderMode(json["renderMode"] | "", renderMode))
        {
            return RenderingControl::Detail::invalidPayload(
                "Field 'renderMode' must be one of off, effect, or external");
        }
        return JsonValidationResult::success();
    }
    [[nodiscard]] static RenderingControl::SetSegmentRenderModeCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentRenderModeCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.renderMode = json["renderMode"] | std::string(SegmentRenderModeEffect).c_str();
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SetSegmentRenderModeCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        json["renderMode"] = command.renderMode.c_str();
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentPaletteCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","paletteSource"],"properties":{"segmentKey":{"type":"string"},"paletteSource":{"type":"string"},"paletteParameters":{"type":"array","items":{"type":"object"}}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            RenderingControl::Detail::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        if (!json["paletteSource"].is<const char*>() && !json["paletteSource"].is<JsonObjectConst>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'paletteSource' must be a string");
        }

        if (!json["paletteParameters"].isNull())
        {
            result = RenderingControl::Detail::requireArrayField(json, "paletteParameters",
                                                                 "Field 'paletteParameters' must be an array");
            if (!result.ok)
            {
                return result;
            }
        }

        return JsonValidationResult::success();
    }
    [[nodiscard]] static RenderingControl::SetSegmentPaletteCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentPaletteCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.paletteSource = paletteSourceFromJsonValue(json["paletteSource"]);
        command.paletteParameters =
            RenderingControl::Detail::parseObjectArray<RenderPaletteParameterConfig>(json, "paletteParameters");
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SetSegmentPaletteCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        json["paletteSource"] = command.paletteSource.c_str();
        RenderingControl::Detail::writeObjectArray(json, "paletteParameters", command.paletteParameters);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentEffectCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","effectId","effectParameters"],"properties":{"segmentKey":{"type":"string"},"effectId":{"type":"string"},"effectParameters":{"type":"array","items":{"type":"object"}}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            RenderingControl::Detail::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        result = RenderingControl::Detail::requireStringField(json, "effectId", "Field 'effectId' must be a string");
        if (!result.ok)
        {
            return result;
        }

        return RenderingControl::Detail::requireArrayField(json, "effectParameters",
                                                           "Field 'effectParameters' must be an array");
    }
    [[nodiscard]] static RenderingControl::SetSegmentEffectCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentEffectCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.effectId = json["effectId"] | "";
        command.effectParameters =
            RenderingControl::Detail::parseObjectArray<RenderEffectParameterConfig>(json, "effectParameters");
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SetSegmentEffectCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        json["effectId"] = command.effectId.c_str();
        RenderingControl::Detail::writeObjectArray(json, "effectParameters", command.effectParameters);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::ReplaceSegmentEffectStagesCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","effectStages"],"properties":{"segmentKey":{"type":"string"},"effectStages":{"type":"array","items":{"type":"object"}}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            RenderingControl::Detail::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        return RenderingControl::Detail::requireArrayField(json, "effectStages",
                                                           "Field 'effectStages' must be an array");
    }
    [[nodiscard]] static RenderingControl::ReplaceSegmentEffectStagesCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::ReplaceSegmentEffectStagesCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.effectStages =
            RenderingControl::Detail::parseObjectArray<RenderEffectStageConfig>(json, "effectStages");
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::ReplaceSegmentEffectStagesCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        RenderingControl::Detail::writeObjectArray(json, "effectStages", command.effectStages);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentOverlayCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","overlayId","overlayParameters"],"properties":{"segmentKey":{"type":"string"},"overlayId":{"type":"string"},"overlayParameters":{"type":"array","items":{"type":"object"}}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            RenderingControl::Detail::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        result =
            RenderingControl::Detail::requireStringField(json, "overlayId", "Field 'overlayId' must be a string");
        if (!result.ok)
        {
            return result;
        }

        return RenderingControl::Detail::requireArrayField(json, "overlayParameters",
                                                           "Field 'overlayParameters' must be an array");
    }
    [[nodiscard]] static RenderingControl::SetSegmentOverlayCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentOverlayCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.overlayId = json["overlayId"] | "";
        command.overlayParameters =
            RenderingControl::Detail::parseObjectArray<RenderEffectParameterConfig>(json, "overlayParameters");
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SetSegmentOverlayCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        json["overlayId"] = command.overlayId.c_str();
        RenderingControl::Detail::writeObjectArray(json, "overlayParameters", command.overlayParameters);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentDisplayCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","colors"],"properties":{"segmentKey":{"type":"string"},"colors":{"type":"array","items":{"type":"object"}}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            RenderingControl::Detail::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        result = RenderingControl::Detail::requireArrayField(json, "colors", "Field 'colors' must be an array");
        if (!result.ok)
        {
            return result;
        }

        for (JsonVariantConst colorValue : json["colors"].as<JsonArrayConst>())
        {
            if (!colorValue.is<JsonObjectConst>())
            {
                return RenderingControl::Detail::invalidPayload("Each color entry must be an object");
            }
        }
        return JsonValidationResult::success();
    }
    [[nodiscard]] static RenderingControl::SetSegmentDisplayCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentDisplayCommand command;
        command.segmentKey = json["segmentKey"] | "";
        JsonArrayConst colorsJson = json["colors"].as<JsonArrayConst>();
        command.colors.reserve(colorsJson.size());
        for (JsonVariantConst colorValue : colorsJson)
        {
            command.colors.push_back(RenderingControl::Detail::readColor(colorValue.as<JsonObjectConst>()));
        }
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SetSegmentDisplayCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        JsonArray colorsJson = json["colors"].to<JsonArray>();
        for (const Color& color : command.colors)
        {
            JsonObject colorJson = colorsJson.add<JsonObject>();
            RenderingControl::Detail::writeColor(colorJson, color);
        }
        return document;
    }
};

} // namespace PicoLED