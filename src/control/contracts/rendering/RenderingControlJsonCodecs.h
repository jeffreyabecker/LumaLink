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
        R"json({"type":"object","required":["segmentKey","enabled","selectedPaletteId","requestedEffectId","resolvedEffectId","resolvedSourceModule","fallbackReason","requestedEffectAvailable","usingFallback","renderedFrames","nextFrameDueAtMs","lastAppliedChangeMask","lastAppliedChangeClass","appliedStateVersion"],"properties":{"segmentKey":{"type":"string"},"enabled":{"type":"boolean"},"selectedPaletteId":{"type":"string"},"requestedEffectId":{"type":"string"},"resolvedEffectId":{"type":"string"},"resolvedSourceModule":{"type":"string"},"fallbackReason":{"type":"string"},"requestedEffectAvailable":{"type":"boolean"},"usingFallback":{"type":"boolean"},"renderedFrames":{"type":"integer"},"nextFrameDueAtMs":{"type":"integer"},"lastAppliedChangeMask":{"type":"integer"},"lastAppliedChangeClass":{"type":"integer"},"appliedStateVersion":{"type":"integer"}}})json";

    [[nodiscard]] static RenderingControl::AppliedRenderSegmentReadModel fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::AppliedRenderSegmentReadModel model;
        model.segmentKey = json["segmentKey"] | "";
        model.enabled = json["enabled"] | true;
        model.selectedPaletteId = json["selectedPaletteId"] | "";
        model.requestedEffectId = json["requestedEffectId"] | "";
        model.resolvedEffectId = json["resolvedEffectId"] | "";
        model.resolvedSourceModule = json["resolvedSourceModule"] | "";
        model.fallbackReason = json["fallbackReason"] | "";
        model.requestedEffectAvailable = json["requestedEffectAvailable"] | false;
        model.usingFallback = json["usingFallback"] | true;
        model.renderedFrames = json["renderedFrames"] | 0;
        model.nextFrameDueAtMs = json["nextFrameDueAtMs"] | 0;
        model.lastAppliedChangeMask = json["lastAppliedChangeMask"] | 0;
        model.lastAppliedChangeClass = json["lastAppliedChangeClass"] | 0;
        model.appliedStateVersion = json["appliedStateVersion"] | 0;
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::AppliedRenderSegmentReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = model.segmentKey.c_str();
        json["enabled"] = model.enabled;
        json["selectedPaletteId"] = model.selectedPaletteId.c_str();
        json["requestedEffectId"] = model.requestedEffectId.c_str();
        json["resolvedEffectId"] = model.resolvedEffectId.c_str();
        json["resolvedSourceModule"] = model.resolvedSourceModule.c_str();
        json["fallbackReason"] = model.fallbackReason.c_str();
        json["requestedEffectAvailable"] = model.requestedEffectAvailable;
        json["usingFallback"] = model.usingFallback;
        json["renderedFrames"] = model.renderedFrames;
        json["nextFrameDueAtMs"] = model.nextFrameDueAtMs;
        json["lastAppliedChangeMask"] = model.lastAppliedChangeMask;
        json["lastAppliedChangeClass"] = model.lastAppliedChangeClass;
        json["appliedStateVersion"] = model.appliedStateVersion;
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::AppliedRenderStateReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","configuredStateVersion","appliedStateVersion","outputGeneration","mappingGeneration","renderedFramesTotal","lastAppliedChangeMask","lastAppliedChangeClass","segments"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"configuredStateVersion":{"type":"integer"},"appliedStateVersion":{"type":"integer"},"outputGeneration":{"type":"integer"},"mappingGeneration":{"type":"integer"},"renderedFramesTotal":{"type":"integer"},"lastAppliedChangeMask":{"type":"integer"},"lastAppliedChangeClass":{"type":"integer"},"segments":{"type":"array","items":{"type":"object"}}}})json";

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
        model.lastAppliedChangeMask = json["lastAppliedChangeMask"] | 0;
        model.lastAppliedChangeClass = json["lastAppliedChangeClass"] | 0;

        for (JsonObjectConst segment : json["segments"].as<JsonArrayConst>())
        {
            model.segments.push_back(
                PicoLED::fromJsonObject<RenderingControl::AppliedRenderSegmentReadModel>(segment));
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
        json["lastAppliedChangeMask"] = model.lastAppliedChangeMask;
        json["lastAppliedChangeClass"] = model.lastAppliedChangeClass;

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

template <> struct JsonContractTraits<RenderingControl::SetSegmentEnabledCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","enabled"],"properties":{"segmentKey":{"type":"string"},"enabled":{"type":"boolean"}}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["segmentKey"].is<const char*>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'segmentKey' must be a string");
        }

        if (!json["enabled"].is<bool>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'enabled' must be a boolean");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static RenderingControl::SetSegmentEnabledCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentEnabledCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.enabled = json["enabled"] | true;
        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SetSegmentEnabledCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        json["enabled"] = command.enabled;
        return document;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentPaletteCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","paletteId"],"properties":{"segmentKey":{"type":"string"},"paletteId":{"type":"string"}}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["segmentKey"].is<const char*>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'segmentKey' must be a string");
        }

        if (!json["paletteId"].is<const char*>())
        {
            return RenderingControl::Detail::invalidPayload("Field 'paletteId' must be a string");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static RenderingControl::SetSegmentPaletteCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentPaletteCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.paletteId = json["paletteId"] | "";
        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SetSegmentPaletteCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["segmentKey"] = command.segmentKey.c_str();
        json["paletteId"] = command.paletteId.c_str();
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

} // namespace PicoLED