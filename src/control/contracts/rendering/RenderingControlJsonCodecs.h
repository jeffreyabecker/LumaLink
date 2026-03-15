#pragma once

#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl::Detail
{

[[nodiscard]] inline JsonValidationResult invalidPayload(std::string message)
{
    return JsonValidationResult::failure("CTL_PAYLOAD_INVALID", std::move(message));
}

template <typename TConfig> void writeNestedConfig(JsonObject& json, const char* key, const TConfig& config)
{
    JsonDocument configDocument = PicoLED::toJsonDocument(config);
    JsonObject nested = json[key].to<JsonObject>();
    nested.set(configDocument.as<JsonObjectConst>());
}

[[nodiscard]] inline uint16_t readColorComponent(const JsonObjectConst& json, const char* lowerKey,
                                                 const char* upperKey)
{
    return static_cast<uint16_t>(json[lowerKey] | json[upperKey] | 0);
}

[[nodiscard]] inline Color readColor(const JsonObjectConst& json)
{
    return Color{
        readColorComponent(json, "r", "R"), readColorComponent(json, "g", "G"), readColorComponent(json, "b", "B"),
        readColorComponent(json, "c", "C"), readColorComponent(json, "w", "W"),
    };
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
        R"json({"type":"object","required":["schemaVersion","stateVersion","outputGeneration","outputsConfig"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"outputGeneration":{"type":"integer"},"outputsConfig":{"type":"object"}}})json";

    [[nodiscard]] static RenderingControl::OutputsConfigReadModel fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::OutputsConfigReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.outputGeneration = json["outputGeneration"] | 0;
        model.outputsConfig = PicoLED::fromJsonObject<OutputsConfig>(json["outputsConfig"].as<JsonObjectConst>());
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::OutputsConfigReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = model.schemaVersion;
        json["stateVersion"] = model.stateVersion;
        json["outputGeneration"] = model.outputGeneration;
        RenderingControl::Detail::writeNestedConfig(json, "outputsConfig", model.outputsConfig);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::AppliedRenderSegmentReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","renderMode","renderedFrames","nextFrameDueAtMs","appliedStateVersion"],"properties":{"segmentKey":{"type":"string"},"renderMode":{"type":"string"},"renderedFrames":{"type":"integer"},"nextFrameDueAtMs":{"type":"integer"},"appliedStateVersion":{"type":"integer"}}})json";

    [[nodiscard]] static RenderingControl::AppliedRenderSegmentReadModel fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::AppliedRenderSegmentReadModel model;
        model.segmentKey = json["segmentKey"] | "";
        model.renderMode = json["renderMode"] | std::string(SegmentRenderModeEffect).c_str();
        model.renderedFrames = json["renderedFrames"] | 0;
        model.nextFrameDueAtMs = json["nextFrameDueAtMs"] | 0;
        model.appliedStateVersion = json["appliedStateVersion"] | 0;
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::AppliedRenderSegmentReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = model.segmentKey.c_str();
        json["renderMode"] = model.renderMode.c_str();
        json["renderedFrames"] = model.renderedFrames;
        json["nextFrameDueAtMs"] = model.nextFrameDueAtMs;
        json["appliedStateVersion"] = model.appliedStateVersion;
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::AppliedRenderStateReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","configuredStateVersion","appliedStateVersion","outputGeneration","mappingGeneration","renderedFramesTotal","segments"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"configuredStateVersion":{"type":"integer"},"appliedStateVersion":{"type":"integer"},"outputGeneration":{"type":"integer"},"mappingGeneration":{"type":"integer"},"renderedFramesTotal":{"type":"integer"},"segments":{"type":"array","items":{"type":"object"}}}})json";

    [[nodiscard]] static RenderingControl::AppliedRenderStateReadModel fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::AppliedRenderStateReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.configuredStateVersion = json["configuredStateVersion"] | 0;
        model.appliedStateVersion = json["appliedStateVersion"] | 0;
        model.outputGeneration = json["outputGeneration"] | 0;
        model.mappingGeneration = json["mappingGeneration"] | 0;
        model.renderedFramesTotal = json["renderedFramesTotal"] | 0;

        for (JsonObjectConst segment : json["segments"].as<JsonArrayConst>())
        {
            model.segments.push_back(PicoLED::fromJsonObject<RenderingControl::AppliedRenderSegmentReadModel>(segment));
        }

        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::AppliedRenderStateReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = model.schemaVersion;
        json["stateVersion"] = model.stateVersion;
        json["configuredStateVersion"] = model.configuredStateVersion;
        json["appliedStateVersion"] = model.appliedStateVersion;
        json["outputGeneration"] = model.outputGeneration;
        json["mappingGeneration"] = model.mappingGeneration;
        json["renderedFramesTotal"] = model.renderedFramesTotal;

        JsonArray segments = json["segments"].to<JsonArray>();
        for (const RenderingControl::AppliedRenderSegmentReadModel& segmentModel : model.segments)
        {
            JsonDocument segmentDocument = PicoLED::toJsonDocument(segmentModel);
            segments.add(segmentDocument.as<JsonObjectConst>());
        }

        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::SegmentConfigReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","mappingGeneration","segmentConfig"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"mappingGeneration":{"type":"integer"},"segmentConfig":{"type":"object"}}})json";

    [[nodiscard]] static RenderingControl::SegmentConfigReadModel fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SegmentConfigReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.mappingGeneration = json["mappingGeneration"] | 0;
        model.segmentConfig = PicoLED::fromJsonObject<SegmentConfig>(json["segmentConfig"].as<JsonObjectConst>());
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SegmentConfigReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = model.schemaVersion;
        json["stateVersion"] = model.stateVersion;
        json["mappingGeneration"] = model.mappingGeneration;
        RenderingControl::Detail::writeNestedConfig(json, "segmentConfig", model.segmentConfig);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::RenderStateConfigReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","renderStateConfig"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"renderStateConfig":{"type":"object"}}})json";

    [[nodiscard]] static RenderingControl::RenderStateConfigReadModel fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::RenderStateConfigReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.renderStateConfig =
            PicoLED::fromJsonObject<RenderStateConfig>(json["renderStateConfig"].as<JsonObjectConst>());
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::RenderStateConfigReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = model.schemaVersion;
        json["stateVersion"] = model.stateVersion;
        RenderingControl::Detail::writeNestedConfig(json, "renderStateConfig", model.renderStateConfig);
        return document;
    }
};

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
        (void)json;
        return RenderingControl::GetOutputsConfigQuery{};
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::GetOutputsConfigQuery& query)
    {
        (void)query;
        JsonDocument document;
        document.to<JsonObject>();
        return document;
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
        (void)json;
        return RenderingControl::GetSegmentConfigQuery{};
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::GetSegmentConfigQuery& query)
    {
        (void)query;
        JsonDocument document;
        document.to<JsonObject>();
        return document;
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
        (void)json;
        return RenderingControl::GetRenderStateConfigQuery{};
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::GetRenderStateConfigQuery& query)
    {
        (void)query;
        JsonDocument document;
        document.to<JsonObject>();
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::GetAppliedRenderStateQuery>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return JsonValidationResult::success();
    }

    [[nodiscard]] static RenderingControl::GetAppliedRenderStateQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return RenderingControl::GetAppliedRenderStateQuery{};
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::GetAppliedRenderStateQuery& query)
    {
        (void)query;
        JsonDocument document;
        document.to<JsonObject>();
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::ReplaceOutputsConfigCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["outputsConfig"],"properties":{"outputsConfig":{"type":"object"}}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["outputsConfig"].is<JsonObjectConst>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'outputsConfig' must be a JSON object");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static RenderingControl::ReplaceOutputsConfigCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::ReplaceOutputsConfigCommand command;
        command.outputsConfig = PicoLED::fromJsonObject<OutputsConfig>(json["outputsConfig"].as<JsonObjectConst>());
        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::ReplaceOutputsConfigCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingControl::Detail::writeNestedConfig(json, "outputsConfig", command.outputsConfig);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::ReplaceSegmentConfigCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentConfig"],"properties":{"segmentConfig":{"type":"object"}}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["segmentConfig"].is<JsonObjectConst>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'segmentConfig' must be a JSON object");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static RenderingControl::ReplaceSegmentConfigCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::ReplaceSegmentConfigCommand command;
        command.segmentConfig = PicoLED::fromJsonObject<SegmentConfig>(json["segmentConfig"].as<JsonObjectConst>());
        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::ReplaceSegmentConfigCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingControl::Detail::writeNestedConfig(json, "segmentConfig", command.segmentConfig);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::ReplaceRenderStateConfigCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["renderStateConfig"],"properties":{"renderStateConfig":{"type":"object"}}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["renderStateConfig"].is<JsonObjectConst>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'renderStateConfig' must be a JSON object");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static RenderingControl::ReplaceRenderStateConfigCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::ReplaceRenderStateConfigCommand command;
        command.renderStateConfig =
            PicoLED::fromJsonObject<RenderStateConfig>(json["renderStateConfig"].as<JsonObjectConst>());
        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::ReplaceRenderStateConfigCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingControl::Detail::writeNestedConfig(json, "renderStateConfig", command.renderStateConfig);
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentRenderModeCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","renderMode"],"properties":{"segmentKey":{"type":"string"},"renderMode":{"type":"string","enum":["off","effect","external"]}}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["segmentKey"].is<const char*>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'segmentKey' must be a string");
        }

        if (!json["renderMode"].is<const char*>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'renderMode' must be a string");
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
        if (!json["segmentKey"].is<const char*>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'segmentKey' must be a string");
        }

        if (!json["paletteSource"].is<const char*>() && !json["paletteSource"].is<JsonObjectConst>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'paletteSource' must be a string");
        }

        if (!json["paletteParameters"].isNull() && !json["paletteParameters"].is<JsonArrayConst>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'paletteParameters' must be an array");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static RenderingControl::SetSegmentPaletteCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentPaletteCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.paletteSource = paletteSourceFromJsonValue(json["paletteSource"]);

        JsonArrayConst parametersJson = json["paletteParameters"].as<JsonArrayConst>();
        command.paletteParameters.reserve(parametersJson.size());
        for (JsonVariantConst parameterValue : parametersJson)
        {
            command.paletteParameters.push_back(
                PicoLED::RenderPaletteParameterConfig::fromJsonObject(parameterValue.as<JsonObjectConst>()));
        }

        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SetSegmentPaletteCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        json["paletteSource"] = command.paletteSource.c_str();

        JsonArray parametersJson = json["paletteParameters"].to<JsonArray>();
        for (const PicoLED::RenderPaletteParameterConfig& parameter : command.paletteParameters)
        {
            JsonObject parameterJson = parametersJson.add<JsonObject>();
            parameter.writeJsonObject(parameterJson);
        }

        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentEffectCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","effectId","effectParameters"],"properties":{"segmentKey":{"type":"string"},"effectId":{"type":"string"},"effectParameters":{"type":"array","items":{"type":"object"}}}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["segmentKey"].is<const char*>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'segmentKey' must be a string");
        }

        if (!json["effectId"].is<const char*>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'effectId' must be a string");
        }

        if (!json["effectParameters"].is<JsonArrayConst>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'effectParameters' must be an array");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static RenderingControl::SetSegmentEffectCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentEffectCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.effectId = json["effectId"] | "";

        JsonArrayConst parametersJson = json["effectParameters"].as<JsonArrayConst>();
        command.effectParameters.reserve(parametersJson.size());
        for (JsonVariantConst parameterValue : parametersJson)
        {
            command.effectParameters.push_back(
                PicoLED::RenderEffectParameterConfig::fromJsonObject(parameterValue.as<JsonObjectConst>()));
        }

        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SetSegmentEffectCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        json["effectId"] = command.effectId.c_str();

        JsonArray parametersJson = json["effectParameters"].to<JsonArray>();
        for (const PicoLED::RenderEffectParameterConfig& parameter : command.effectParameters)
        {
            JsonObject parameterJson = parametersJson.add<JsonObject>();
            parameter.writeJsonObject(parameterJson);
        }

        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::ReplaceSegmentEffectStagesCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","effectStages"],"properties":{"segmentKey":{"type":"string"},"effectStages":{"type":"array","items":{"type":"object"}}}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["segmentKey"].is<const char*>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'segmentKey' must be a string");
        }

        if (!json["effectStages"].is<JsonArrayConst>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'effectStages' must be an array");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static RenderingControl::ReplaceSegmentEffectStagesCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::ReplaceSegmentEffectStagesCommand command;
        command.segmentKey = json["segmentKey"] | "";

        JsonArrayConst stagesJson = json["effectStages"].as<JsonArrayConst>();
        command.effectStages.reserve(stagesJson.size());
        for (JsonVariantConst stageValue : stagesJson)
        {
            command.effectStages.push_back(RenderEffectStageConfig::fromJsonObject(stageValue.as<JsonObjectConst>()));
        }

        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::ReplaceSegmentEffectStagesCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();

        JsonArray stagesJson = json["effectStages"].to<JsonArray>();
        for (const RenderEffectStageConfig& stageConfig : command.effectStages)
        {
            JsonObject stageJson = stagesJson.add<JsonObject>();
            stageConfig.writeJsonObject(stageJson);
        }

        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentOverlayCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","overlayId","overlayParameters"],"properties":{"segmentKey":{"type":"string"},"overlayId":{"type":"string"},"overlayParameters":{"type":"array","items":{"type":"object"}}}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["segmentKey"].is<const char*>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'segmentKey' must be a string");
        }

        if (!json["overlayId"].is<const char*>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'overlayId' must be a string");
        }

        if (!json["overlayParameters"].is<JsonArrayConst>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'overlayParameters' must be an array");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static RenderingControl::SetSegmentOverlayCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentOverlayCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.overlayId = json["overlayId"] | "";

        JsonArrayConst parametersJson = json["overlayParameters"].as<JsonArrayConst>();
        command.overlayParameters.reserve(parametersJson.size());
        for (JsonVariantConst parameterValue : parametersJson)
        {
            command.overlayParameters.push_back(
                PicoLED::RenderEffectParameterConfig::fromJsonObject(parameterValue.as<JsonObjectConst>()));
        }

        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SetSegmentOverlayCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        json["overlayId"] = command.overlayId.c_str();

        JsonArray parametersJson = json["overlayParameters"].to<JsonArray>();
        for (const PicoLED::RenderEffectParameterConfig& parameter : command.overlayParameters)
        {
            JsonObject parameterJson = parametersJson.add<JsonObject>();
            parameter.writeJsonObject(parameterJson);
        }

        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentDisplayCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","colors"],"properties":{"segmentKey":{"type":"string"},"colors":{"type":"array","items":{"type":"object"}}}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["segmentKey"].is<const char*>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'segmentKey' must be a string");
        }

        if (!json["colors"].is<JsonArrayConst>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'colors' must be an array");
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