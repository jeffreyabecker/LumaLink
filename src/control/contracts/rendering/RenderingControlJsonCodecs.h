#pragma once

#include "kernel/RenderingManagerSerialization.h"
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

[[nodiscard]] inline const char* outputKindToString(const OutputKind kind)
{
    switch (kind)
    {
        case OutputKind::Strip:
            return "strip";
        case OutputKind::Light:
            return "light";
    }

    return "strip";
}

[[nodiscard]] inline OutputKind outputKindFromString(const std::string_view kind)
{
    if (kind == "light")
    {
        return OutputKind::Light;
    }

    return OutputKind::Strip;
}

[[nodiscard]] inline const char* lightChannelKey(const char channel)
{
    switch (channel)
    {
        case 'R':
            return "R";
        case 'G':
            return "G";
        case 'B':
            return "B";
        case 'W':
            return "W";
        case 'C':
            return "C";
    }

    return "W";
}

[[nodiscard]] inline const char* oneWireCadenceToString(const OneWireCadence cadence)
{
    return cadence == OneWireCadence::FourStep ? "fourStep" : "threeStep";
}

[[nodiscard]] inline OneWireCadence oneWireCadenceFromString(const std::string_view cadence,
                                                             const OneWireCadence fallback = OneWireCadence::ThreeStep)
{
    if (cadence == "fourStep")
    {
        return OneWireCadence::FourStep;
    }

    if (cadence == "threeStep")
    {
        return OneWireCadence::ThreeStep;
    }

    return fallback;
}

[[nodiscard]] inline OneWireTimingConfig defaultOneWireTimingForType(const std::string_view type)
{
    if (type == "Tm1814")
    {
        return OneWireTimingConfig{360, 720, 720, 360, 200000, OneWireCadence::ThreeStep};
    }

    if (type == "Tm1829")
    {
        return OneWireTimingConfig{300, 800, 800, 300, 500000, OneWireCadence::ThreeStep};
    }

    return OneWireTimingConfig{};
}

[[nodiscard]] inline OneWireTimingConfig oneWireTimingFromJsonObject(const JsonObjectConst& json,
                                                                     const OneWireTimingConfig fallback)
{
    if (json.isNull())
    {
        return fallback;
    }

    OneWireTimingConfig timing = fallback;
    timing.t0hNs = json["t0hNs"] | timing.t0hNs;
    timing.t0lNs = json["t0lNs"] | timing.t0lNs;
    timing.t1hNs = json["t1hNs"] | timing.t1hNs;
    timing.t1lNs = json["t1lNs"] | timing.t1lNs;
    timing.resetNs = json["resetNs"] | timing.resetNs;
    timing.cadence = oneWireCadenceFromString(json["cadence"] | "", timing.cadence);
    return timing;
}

inline void writeOneWireTimingJson(JsonObject& json, const OneWireTimingConfig& timing)
{
    json["t0hNs"] = timing.t0hNs;
    json["t0lNs"] = timing.t0lNs;
    json["t1hNs"] = timing.t1hNs;
    json["t1lNs"] = timing.t1lNs;
    json["resetNs"] = timing.resetNs;
    json["cadence"] = oneWireCadenceToString(timing.cadence);
}

[[nodiscard]] inline const char* renderStateParameterValueTypeName(const RenderStateConfigParameterValue& value)
{
    if (std::holds_alternative<int32_t>(value))
    {
        return "integer";
    }

    if (std::holds_alternative<float>(value))
    {
        return "float";
    }

    if (std::holds_alternative<bool>(value))
    {
        return "boolean";
    }

    return "string";
}

[[nodiscard]] inline RenderStateConfigParameterValue renderStateParameterValueFromJson(const JsonVariantConst& json,
                                                                                       const std::string_view valueType)
{
    if (valueType == "boolean")
    {
        return json | false;
    }

    if (valueType == "string")
    {
        return std::string(json | "");
    }

    if (valueType == "float")
    {
        return static_cast<float>(json | 0.0f);
    }

    if (valueType == "integer")
    {
        return static_cast<int32_t>(json | 0);
    }

    if (json.is<bool>())
    {
        return json.as<bool>();
    }

    if (json.is<const char*>())
    {
        return std::string(json | "");
    }

    if (json.is<float>() || json.is<double>())
    {
        return static_cast<float>(json | 0.0f);
    }

    return static_cast<int32_t>(json | 0);
}

inline void writeRenderStateParameterValue(JsonObject& json, const char* key,
                                           const RenderStateConfigParameterValue& value)
{
    std::visit([&json, key](const auto& concreteValue) { json[key] = concreteValue; }, value);
}

[[nodiscard]] inline RenderEffectParameterConfig parseRenderEffectParameterConfig(const JsonObjectConst& json)
{
    RenderEffectParameterConfig config;
    config.id = json["id"] | "";
    config.value = renderStateParameterValueFromJson(json["value"].as<JsonVariantConst>(), json["valueType"] | "");
    return config;
}

inline void writeRenderEffectParameterConfig(JsonObject& json, const RenderEffectParameterConfig& config)
{
    json["id"] = config.id.c_str();
    json["valueType"] = renderStateParameterValueTypeName(config.value);
    writeRenderStateParameterValue(json, "value", config.value);
}

[[nodiscard]] inline RenderEffectStageConfig parseRenderEffectStageConfig(const JsonObjectConst& json)
{
    RenderEffectStageConfig config;
    config.effectId = json["effectId"] | "";
    config.enabled = json["enabled"].isNull() ? true : static_cast<bool>(json["enabled"] | true);

    JsonArrayConst parametersJson = json["parameters"].as<JsonArrayConst>();
    config.parameters.reserve(parametersJson.size());
    for (JsonVariantConst parameterValue : parametersJson)
    {
        config.parameters.push_back(parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
    }

    return config;
}

inline void writeRenderEffectStageConfig(JsonObject& json, const RenderEffectStageConfig& config)
{
    json["effectId"] = config.effectId.c_str();
    json["enabled"] = config.enabled;

    JsonArray parametersJson = json["parameters"].to<JsonArray>();
    for (const RenderEffectParameterConfig& parameter : config.parameters)
    {
        JsonObject parameterJson = parametersJson.add<JsonObject>();
        writeRenderEffectParameterConfig(parameterJson, parameter);
    }
}

[[nodiscard]] inline StripOutputConfig parseStripOutputConfig(const JsonObjectConst& json)
{
    StripOutputConfig config;
    config.key = json["key"] | "";
    config.enabled = json["enabled"] | true;
    config.type = json["type"] | "Ws2812x";
    config.length = json["length"] | 1U;
    config.reversed = json["reversed"] | false;
    config.invertedOutput = json["invertedOutput"] | false;
    config.invertGamma = json["invertGamma"] | false;
    config.gammaMethod = json["gammaMethod"] | "none";
    config.autoWhiteLevel = json["autoWhiteLevel"] | "none";
    config.colorOrder = json["colorOrder"] | "GRB";
    config.protocolColorModel = json["protocolColorModel"] | "rgb";
    config.idleHigh = json["idleHigh"] | false;
    config.pioUnit = static_cast<uint8_t>(json["pioUnit"] | 0);
    config.timing = defaultOneWireTimingForType(config.type);

    JsonObjectConst timingJson = json["timing"].as<JsonObjectConst>();
    config.timing = oneWireTimingFromJsonObject(timingJson, config.timing);

    if (!json["pin"].isNull())
    {
        config.pin = static_cast<uint8_t>(json["pin"].as<uint32_t>());
    }

    JsonArrayConst pinArray = json["pins"].as<JsonArrayConst>();
    if (!pinArray.isNull() && pinArray.size() == 2)
    {
        config.pins = std::array<uint8_t, 2>{static_cast<uint8_t>(pinArray[0].as<uint32_t>()),
                                             static_cast<uint8_t>(pinArray[1].as<uint32_t>())};
    }

    if (!json["frequencyKHz"].isNull())
    {
        config.frequencyKHz = json["frequencyKHz"].as<uint32_t>();
    }

    return config;
}

inline void writeStripOutputConfig(JsonObject& json, const StripOutputConfig& config)
{
    json["kind"] = outputKindToString(OutputKind::Strip);
    json["key"] = config.key.c_str();
    json["enabled"] = config.enabled;
    json["type"] = config.type.c_str();
    json["length"] = config.length;
    json["reversed"] = config.reversed;
    json["invertedOutput"] = config.invertedOutput;
    json["invertGamma"] = config.invertGamma;
    json["gammaMethod"] = config.gammaMethod.c_str();
    json["autoWhiteLevel"] = config.autoWhiteLevel.c_str();
    json["colorOrder"] = config.colorOrder.c_str();
    json["protocolColorModel"] = config.protocolColorModel.c_str();
    json["idleHigh"] = config.idleHigh;
    json["pioUnit"] = config.pioUnit;

    JsonObject timingJson = json["timing"].to<JsonObject>();
    writeOneWireTimingJson(timingJson, config.timing);

    writeOptional(json, "pin", config.pin);
    if (config.pins.has_value())
    {
        JsonArray jsonPins = json["pins"].to<JsonArray>();
        jsonPins.add((*config.pins)[0]);
        jsonPins.add((*config.pins)[1]);
    }

    writeOptional(json, "frequencyKHz", config.frequencyKHz);
}

[[nodiscard]] inline LightOutputConfig parseLightOutputConfig(const JsonObjectConst& json)
{
    LightOutputConfig config;
    config.key = json["key"] | "";
    config.enabled = json["enabled"] | true;
    config.driver = json["driver"] | "pwm";
    config.providerId = json["providerId"] | "";
    config.pixelBacked = json["pixelBacked"] | false;

    JsonObjectConst channelPinsJson = json["channelPins"].as<JsonObjectConst>();
    if (!channelPinsJson.isNull())
    {
        for (const char channel : std::array<char, 5>{'R', 'G', 'B', 'W', 'C'})
        {
            if (!channelPinsJson[lightChannelKey(channel)].isNull())
            {
                config.channelPins[channel] =
                    static_cast<uint8_t>(channelPinsJson[lightChannelKey(channel)].as<uint32_t>());
            }
        }
    }

    return config;
}

inline void writeLightOutputConfig(JsonObject& json, const LightOutputConfig& config)
{
    json["kind"] = outputKindToString(OutputKind::Light);
    json["key"] = config.key.c_str();
    json["enabled"] = config.enabled;
    json["driver"] = config.driver.c_str();
    json["pixelBacked"] = config.pixelBacked;

    if (!config.providerId.empty())
    {
        json["providerId"] = config.providerId.c_str();
    }

    JsonObject jsonChannelPins = json["channelPins"].to<JsonObject>();
    for (const char channel : std::array<char, 5>{'R', 'G', 'B', 'W', 'C'})
    {
        const auto pinIterator = config.channelPins.find(channel);
        if (pinIterator != config.channelPins.end())
        {
            jsonChannelPins[lightChannelKey(channel)] = pinIterator->second;
        }
    }
}

[[nodiscard]] inline OutputConfig parseOutputConfig(const JsonObjectConst& json)
{
    const OutputKind parsedKind = outputKindFromString(json["kind"] | "strip");

    switch (parsedKind)
    {
        case OutputKind::Light:
            return OutputConfig{parsedKind,
                                std::variant<StripOutputConfig, LightOutputConfig>(parseLightOutputConfig(json))};
        case OutputKind::Strip:
        default:
            return OutputConfig{parsedKind,
                                std::variant<StripOutputConfig, LightOutputConfig>(parseStripOutputConfig(json))};
    }
}

inline void writeOutputConfig(JsonObject& json, const OutputConfig& output)
{
    std::visit(
        [&json](const auto& outputConfig)
        {
            using TOutputConfig = std::decay_t<decltype(outputConfig)>;
            if constexpr (std::same_as<TOutputConfig, StripOutputConfig>)
            {
                writeStripOutputConfig(json, outputConfig);
            }
            else
            {
                writeLightOutputConfig(json, outputConfig);
            }
        },
        output.value);
}

[[nodiscard]] inline OutputsConfig parseOutputsConfig(const JsonObjectConst& json)
{
    OutputsConfig config;

    JsonArrayConst outputsJson = json["outputs"].as<JsonArrayConst>();
    config.outputs.reserve(outputsJson.size());
    for (JsonVariantConst outputValue : outputsJson)
    {
        config.outputs.emplace_back(parseOutputConfig(outputValue.as<JsonObjectConst>()));
    }

    return config;
}

inline void writeOutputsConfig(JsonObject& json, const OutputsConfig& config)
{
    JsonArray outputsJson = json["outputs"].to<JsonArray>();
    for (const OutputConfig& output : config.outputs)
    {
        JsonObject outputJson = outputsJson.add<JsonObject>();
        writeOutputConfig(outputJson, output);
    }
}

[[nodiscard]] inline SegmentRunConfig parseSegmentRunConfig(const JsonObjectConst& json)
{
    SegmentRunConfig config;
    config.outputKey = json["outputKey"] | "";
    config.physicalStart = json["physicalStart"] | 0U;
    config.physicalLength = json["physicalLength"] | 0U;
    return config;
}

inline void writeSegmentRunConfig(JsonObject& json, const SegmentRunConfig& config)
{
    json["outputKey"] = config.outputKey.c_str();
    json["physicalStart"] = config.physicalStart;
    json["physicalLength"] = config.physicalLength;
}

[[nodiscard]] inline SegmentDefinitionConfig parseSegmentDefinitionConfig(const JsonObjectConst& json)
{
    SegmentDefinitionConfig config;
    config.title = json["title"] | "";
    config.key = json["key"] | "";

    JsonArrayConst runsJson = json["runs"].as<JsonArrayConst>();
    config.runs.reserve(runsJson.size());
    for (JsonVariantConst runValue : runsJson)
    {
        config.runs.push_back(parseSegmentRunConfig(runValue.as<JsonObjectConst>()));
    }

    return config;
}

inline void writeSegmentDefinitionConfig(JsonObject& json, const SegmentDefinitionConfig& config)
{
    json["title"] = config.title.c_str();
    json["key"] = config.key.c_str();

    JsonArray runsJson = json["runs"].to<JsonArray>();
    for (const SegmentRunConfig& run : config.runs)
    {
        JsonObject runJson = runsJson.add<JsonObject>();
        writeSegmentRunConfig(runJson, run);
    }
}

[[nodiscard]] inline SegmentConfig parseSegmentConfig(const JsonObjectConst& json)
{
    SegmentConfig config;

    JsonArrayConst segmentsJson = json["segments"].as<JsonArrayConst>();
    config.segments.reserve(segmentsJson.size());
    for (JsonVariantConst segmentValue : segmentsJson)
    {
        config.segments.push_back(parseSegmentDefinitionConfig(segmentValue.as<JsonObjectConst>()));
    }

    return config;
}

inline void writeSegmentConfig(JsonObject& json, const SegmentConfig& config)
{
    JsonArray segmentsJson = json["segments"].to<JsonArray>();
    for (const SegmentDefinitionConfig& segment : config.segments)
    {
        JsonObject segmentJson = segmentsJson.add<JsonObject>();
        writeSegmentDefinitionConfig(segmentJson, segment);
    }
}

[[nodiscard]] inline SegmentRenderStateConfig parseSegmentRenderStateConfig(const JsonObjectConst& json)
{
    SegmentRenderStateConfig config;
    config.segmentKey = json["segmentKey"] | "";

    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    if (!tryParseSegmentRenderMode(json["renderMode"] | "", renderMode))
    {
        renderMode = (json["enabled"] | true) ? SegmentRenderMode::Effect : SegmentRenderMode::Off;
    }
    config.renderMode = renderMode;
    config.paletteSource = paletteSourceFromJsonValue(json["paletteSource"]);

    JsonArrayConst paletteParametersJson = json["paletteParameters"].as<JsonArrayConst>();
    config.paletteParameters.reserve(paletteParametersJson.size());
    for (JsonVariantConst parameterValue : paletteParametersJson)
    {
        config.paletteParameters.push_back(parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
    }

    if (json["effectStages"].is<JsonArrayConst>())
    {
        JsonArrayConst stagesJson = json["effectStages"].as<JsonArrayConst>();
        config.effectStages.reserve(stagesJson.size());
        for (JsonVariantConst stageValue : stagesJson)
        {
            config.effectStages.push_back(parseRenderEffectStageConfig(stageValue.as<JsonObjectConst>()));
        }
    }
    else
    {
        RenderEffectStageConfig baseStage;
        baseStage.effectId = json["effectId"] | "";

        JsonArrayConst parametersJson = json["effectParameters"].as<JsonArrayConst>();
        baseStage.parameters.reserve(parametersJson.size());
        for (JsonVariantConst parameterValue : parametersJson)
        {
            baseStage.parameters.push_back(parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
        }

        if (!baseStage.effectId.empty() || !baseStage.parameters.empty())
        {
            config.effectStages.push_back(std::move(baseStage));
        }

        RenderEffectStageConfig overlayStage;
        overlayStage.effectId = json["overlayId"] | "";

        JsonArrayConst overlayParametersJson = json["overlayParameters"].as<JsonArrayConst>();
        overlayStage.parameters.reserve(overlayParametersJson.size());
        for (JsonVariantConst parameterValue : overlayParametersJson)
        {
            overlayStage.parameters.push_back(parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
        }

        if (!overlayStage.effectId.empty() || !overlayStage.parameters.empty())
        {
            config.effectStages.push_back(std::move(overlayStage));
        }
    }

    return config;
}

inline void writeSegmentRenderStateConfig(JsonObject& json, const SegmentRenderStateConfig& config)
{
    json["segmentKey"] = config.segmentKey.c_str();
    json["renderMode"] = toString(config.renderMode).data();
    json["paletteSource"] = config.paletteSource.c_str();

    JsonArray paletteParametersJson = json["paletteParameters"].to<JsonArray>();
    for (const RenderPaletteParameterConfig& parameter : config.paletteParameters)
    {
        JsonObject parameterJson = paletteParametersJson.add<JsonObject>();
        writeRenderEffectParameterConfig(parameterJson, parameter);
    }

    JsonArray effectStagesJson = json["effectStages"].to<JsonArray>();
    for (const RenderEffectStageConfig& effectStage : config.effectStages)
    {
        JsonObject effectStageJson = effectStagesJson.add<JsonObject>();
        writeRenderEffectStageConfig(effectStageJson, effectStage);
    }
}

[[nodiscard]] inline RenderStateConfig parseRenderStateConfig(const JsonObjectConst& json)
{
    RenderStateConfig config;

    JsonArrayConst segmentsJson = json["segments"].as<JsonArrayConst>();
    config.segments.reserve(segmentsJson.size());
    for (JsonVariantConst segmentValue : segmentsJson)
    {
        config.segments.push_back(parseSegmentRenderStateConfig(segmentValue.as<JsonObjectConst>()));
    }

    return config;
}

inline void writeRenderStateConfig(JsonObject& json, const RenderStateConfig& config)
{
    JsonArray segmentsJson = json["segments"].to<JsonArray>();
    for (const SegmentRenderStateConfig& segment : config.segments)
    {
        JsonObject segmentJson = segmentsJson.add<JsonObject>();
        writeSegmentRenderStateConfig(segmentJson, segment);
    }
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
        model.outputsConfig = RenderingControl::Detail::parseOutputsConfig(json["outputsConfig"].as<JsonObjectConst>());
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::OutputsConfigReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = model.schemaVersion;
        json["stateVersion"] = model.stateVersion;
        json["outputGeneration"] = model.outputGeneration;
        JsonObject outputsConfigJson = json["outputsConfig"].to<JsonObject>();
        RenderingControl::Detail::writeOutputsConfig(outputsConfigJson, model.outputsConfig);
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
        model.segmentConfig = RenderingControl::Detail::parseSegmentConfig(json["segmentConfig"].as<JsonObjectConst>());
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::SegmentConfigReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = model.schemaVersion;
        json["stateVersion"] = model.stateVersion;
        json["mappingGeneration"] = model.mappingGeneration;
        JsonObject segmentConfigJson = json["segmentConfig"].to<JsonObject>();
        RenderingControl::Detail::writeSegmentConfig(segmentConfigJson, model.segmentConfig);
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
            RenderingControl::Detail::parseRenderStateConfig(json["renderStateConfig"].as<JsonObjectConst>());
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::RenderStateConfigReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = model.schemaVersion;
        json["stateVersion"] = model.stateVersion;
        JsonObject renderStateConfigJson = json["renderStateConfig"].to<JsonObject>();
        RenderingControl::Detail::writeRenderStateConfig(renderStateConfigJson, model.renderStateConfig);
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
        command.outputsConfig =
            RenderingControl::Detail::parseOutputsConfig(json["outputsConfig"].as<JsonObjectConst>());
        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::ReplaceOutputsConfigCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        JsonObject outputsConfigJson = json["outputsConfig"].to<JsonObject>();
        RenderingControl::Detail::writeOutputsConfig(outputsConfigJson, command.outputsConfig);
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
        command.segmentConfig =
            RenderingControl::Detail::parseSegmentConfig(json["segmentConfig"].as<JsonObjectConst>());
        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::ReplaceSegmentConfigCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        JsonObject segmentConfigJson = json["segmentConfig"].to<JsonObject>();
        RenderingControl::Detail::writeSegmentConfig(segmentConfigJson, command.segmentConfig);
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
            RenderingControl::Detail::parseRenderStateConfig(json["renderStateConfig"].as<JsonObjectConst>());
        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderingControl::ReplaceRenderStateConfigCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        JsonObject renderStateConfigJson = json["renderStateConfig"].to<JsonObject>();
        RenderingControl::Detail::writeRenderStateConfig(renderStateConfigJson, command.renderStateConfig);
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
                RenderingControl::Detail::parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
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
            RenderingControl::Detail::writeRenderEffectParameterConfig(parameterJson, parameter);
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
                RenderingControl::Detail::parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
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
            RenderingControl::Detail::writeRenderEffectParameterConfig(parameterJson, parameter);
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
            command.effectStages.push_back(
                RenderingControl::Detail::parseRenderEffectStageConfig(stageValue.as<JsonObjectConst>()));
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
            RenderingControl::Detail::writeRenderEffectStageConfig(stageJson, stageConfig);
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
                RenderingControl::Detail::parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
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
            RenderingControl::Detail::writeRenderEffectParameterConfig(parameterJson, parameter);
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