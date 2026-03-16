#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "ColorTypes.h"
#include "config/RenderingConfigs.h"
#include "control/contracts/rendering/RenderingJsonCodecs.h"
#include "render/PaletteDefinitions.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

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

struct AddOutputCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.output.add";

    OutputConfig output;
};

struct RemoveOutputCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.output.remove";

    std::string outputKey;
};

struct AddSegmentDefinitionCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.add";

    SegmentDefinitionConfig segment;
};

struct RemoveSegmentDefinitionCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.remove";

    std::string segmentKey;
};

struct UpsertSegmentStateCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.state.upsert";

    SegmentRenderStateConfig segment;
};

struct RemoveSegmentStateCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.state.remove";

    std::string segmentKey;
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

struct SetSegmentEffectStageCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.effect-stage.set";

    std::string segmentKey;
    uint32_t stageIndex = 0;
    RenderEffectStageConfig effectStage;
};

struct RemoveSegmentEffectStageCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.effect-stage.remove";

    std::string segmentKey;
    uint32_t stageIndex = 0;
};

struct SetSegmentEffectStagesCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.effect-stages.set";

    std::string segmentKey;
    std::vector<RenderEffectStageConfig> effectStages;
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

[[nodiscard]] inline JsonValidationResult requireUint32Field(const JsonObjectConst& json, const char* key,
                                                             const char* message)
{
    if (!(json[key].is<uint32_t>() || json[key].is<uint16_t>() || json[key].is<uint8_t>() || json[key].is<int>()))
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

template <typename TItem>
inline void writeObjectArray(JsonObject& json, const char* key, const std::vector<TItem>& items)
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

template <> struct JsonContractTraits<RenderingControl::GetOutputsConfigQuery>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        (void)json;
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
        (void)json;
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
        (void)json;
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

template <> struct JsonContractTraits<RenderingControl::AddOutputCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["output"],"properties":{"output":{"type":"object"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return RenderingControl::Detail::requireObjectField(json, "output", "Field 'output' must be a JSON object");
    }
    [[nodiscard]] static RenderingControl::AddOutputCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::AddOutputCommand command;
        command.output = RenderingControl::Detail::parseWrappedObject<OutputConfig>(json, "output");
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::AddOutputCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingControl::Detail::writeWrappedObject(json, "output", command.output);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::RemoveOutputCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["outputKey"],"properties":{"outputKey":{"type":"string"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return RenderingControl::Detail::requireStringField(json, "outputKey", "Field 'outputKey' must be a string");
    }
    [[nodiscard]] static RenderingControl::RemoveOutputCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::RemoveOutputCommand command;
        command.outputKey = json["outputKey"] | "";
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::RemoveOutputCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["outputKey"] = command.outputKey.c_str();
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::AddSegmentDefinitionCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segment"],"properties":{"segment":{"type":"object"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return RenderingControl::Detail::requireObjectField(json, "segment", "Field 'segment' must be a JSON object");
    }
    [[nodiscard]] static RenderingControl::AddSegmentDefinitionCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::AddSegmentDefinitionCommand command;
        command.segment = RenderingControl::Detail::parseWrappedObject<SegmentDefinitionConfig>(json, "segment");
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::AddSegmentDefinitionCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingControl::Detail::writeWrappedObject(json, "segment", command.segment);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::RemoveSegmentDefinitionCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey"],"properties":{"segmentKey":{"type":"string"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return RenderingControl::Detail::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    }
    [[nodiscard]] static RenderingControl::RemoveSegmentDefinitionCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::RemoveSegmentDefinitionCommand command;
        command.segmentKey = json["segmentKey"] | "";
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::RemoveSegmentDefinitionCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::UpsertSegmentStateCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segment"],"properties":{"segment":{"type":"object"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return RenderingControl::Detail::requireObjectField(json, "segment", "Field 'segment' must be a JSON object");
    }
    [[nodiscard]] static RenderingControl::UpsertSegmentStateCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::UpsertSegmentStateCommand command;
        command.segment = RenderingControl::Detail::parseWrappedObject<SegmentRenderStateConfig>(json, "segment");
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::UpsertSegmentStateCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingControl::Detail::writeWrappedObject(json, "segment", command.segment);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::RemoveSegmentStateCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey"],"properties":{"segmentKey":{"type":"string"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return RenderingControl::Detail::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    }
    [[nodiscard]] static RenderingControl::RemoveSegmentStateCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::RemoveSegmentStateCommand command;
        command.segmentKey = json["segmentKey"] | "";
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::RemoveSegmentStateCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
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

        result =
            RenderingControl::Detail::requireStringField(json, "renderMode", "Field 'renderMode' must be a string");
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

template <> struct JsonContractTraits<RenderingControl::SetSegmentEffectStageCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","stageIndex","effectStage"],"properties":{"segmentKey":{"type":"string"},"stageIndex":{"type":"integer","minimum":0},"effectStage":{"type":"object"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            RenderingControl::Detail::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        result = RenderingControl::Detail::requireUint32Field(json, "stageIndex",
                                                              "Field 'stageIndex' must be a non-negative integer");
        if (!result.ok)
        {
            return result;
        }

        return RenderingControl::Detail::requireObjectField(json, "effectStage",
                                                            "Field 'effectStage' must be a JSON object");
    }
    [[nodiscard]] static RenderingControl::SetSegmentEffectStageCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentEffectStageCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.stageIndex = json["stageIndex"] | 0U;
        command.effectStage =
            RenderingControl::Detail::parseWrappedObject<RenderEffectStageConfig>(json, "effectStage");
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SetSegmentEffectStageCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        json["stageIndex"] = command.stageIndex;
        RenderingControl::Detail::writeWrappedObject(json, "effectStage", command.effectStage);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::RemoveSegmentEffectStageCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","stageIndex"],"properties":{"segmentKey":{"type":"string"},"stageIndex":{"type":"integer","minimum":0}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            RenderingControl::Detail::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        return RenderingControl::Detail::requireUint32Field(json, "stageIndex",
                                                            "Field 'stageIndex' must be a non-negative integer");
    }
    [[nodiscard]] static RenderingControl::RemoveSegmentEffectStageCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::RemoveSegmentEffectStageCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.stageIndex = json["stageIndex"] | 0U;
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::RemoveSegmentEffectStageCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        json["stageIndex"] = command.stageIndex;
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentEffectStagesCommand>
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
    [[nodiscard]] static RenderingControl::SetSegmentEffectStagesCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentEffectStagesCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.effectStages =
            RenderingControl::Detail::parseObjectArray<RenderEffectStageConfig>(json, "effectStages");
        return command;
    }
    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SetSegmentEffectStagesCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        RenderingControl::Detail::writeObjectArray(json, "effectStages", command.effectStages);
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