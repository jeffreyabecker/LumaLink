#pragma once

#include <ArduinoJson.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <type_traits>
#include <vector>

#include "config/RenderingConfigs.h"
#include "render/PaletteDefinitions.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingManagerSerialization::Detail
{

static constexpr const char* OutputsDocumentKey = "outputs.msgpack";
static constexpr const char* SegmentDocumentKey = "segments.msgpack";
static constexpr const char* RenderStateDocumentKey = "render-state.msgpack";

namespace SegmentJsonKeys
{
static constexpr const char* OutputKey = "out";
static constexpr const char* PhysicalStart = "ps";
static constexpr const char* PhysicalLength = "pl";
static constexpr const char* Title = "ttl";
static constexpr const char* Key = "id";
static constexpr const char* Runs = "runs";
static constexpr const char* Segments = "segs";
} // namespace SegmentJsonKeys

namespace OutputJsonKeys
{
static constexpr const char* Kind = "kd";
static constexpr const char* Key = "id";
static constexpr const char* Enabled = "en";
static constexpr const char* Type = "tp";
static constexpr const char* Length = "len";
static constexpr const char* Reversed = "rev";
static constexpr const char* InvertedOutput = "inv";
static constexpr const char* InvertGamma = "igm";
static constexpr const char* GammaMethod = "gam";
static constexpr const char* AutoWhiteLevel = "awl";
static constexpr const char* ColorOrder = "ord";
static constexpr const char* ProtocolColorModel = "pcm";
static constexpr const char* Timing = "tim";
static constexpr const char* IdleHigh = "idh";
static constexpr const char* Pin = "pin";
static constexpr const char* Pins = "pins";
static constexpr const char* PioUnit = "pio";
static constexpr const char* FrequencyKHz = "freq";
static constexpr const char* Driver = "drv";
static constexpr const char* ProviderId = "prov";
static constexpr const char* ChannelPins = "chan";
static constexpr const char* PixelBacked = "px";
static constexpr const char* T0hNs = "tah";
static constexpr const char* T0lNs = "tal";
static constexpr const char* T1hNs = "tbh";
static constexpr const char* T1lNs = "tbl";
static constexpr const char* ResetNs = "rst";
static constexpr const char* Cadence = "cad";
static constexpr const char* Outputs = "outs";
} // namespace OutputJsonKeys

namespace RenderStateJsonKeys
{
static constexpr const char* Id = "id";
static constexpr const char* Value = "val";
static constexpr const char* EffectId = "eid";
static constexpr const char* Enabled = "en";
static constexpr const char* Parameters = "prm";
static constexpr const char* SegmentKey = "seg";
static constexpr const char* RenderMode = "rm";
static constexpr const char* PaletteSource = "pal";
static constexpr const char* PaletteParameters = "pp";
static constexpr const char* EffectStages = "stg";
static constexpr const char* EffectParameters = "ep";
static constexpr const char* OverlayId = "oid";
static constexpr const char* OverlayParameters = "op";
static constexpr const char* Segments = "segs";
} // namespace RenderStateJsonKeys

static constexpr std::array<char, 5> LightChannels = {'R', 'G', 'B', 'W', 'C'};
static constexpr std::array<const char*, 5> LightChannelNames = {"r", "g", "b", "w", "c"};

struct OneWireTimingEntry
{
    std::string_view typeName;
    OneWireTimingConfig timing;
};

static constexpr std::array<OneWireTimingEntry, 2> OneWireTimingEntries = {{
    {"Tm1814", OneWireTimingConfig{360, 720, 720, 360, 200000, OneWireCadence::ThreeStep}},
    {"Tm1829", OneWireTimingConfig{300, 800, 800, 300, 500000, OneWireCadence::ThreeStep}},
}};

[[nodiscard]] inline uint8_t outputKindToStoredValue(const OutputKind kind)
{
    return static_cast<uint8_t>(kind);
}

[[nodiscard]] inline OutputKind outputKindFromJson(const JsonVariantConst& json)
{
    if (json.is<uint8_t>() || json.is<uint16_t>() || json.is<uint32_t>() || json.is<int>())
    {
        const uint8_t storedValue = static_cast<uint8_t>(json.as<uint32_t>());
        if (storedValue <= static_cast<uint8_t>(OutputKind::Light))
        {
            return static_cast<OutputKind>(storedValue);
        }
    }

    return OutputKind::Strip;
}

[[nodiscard]] inline const char* lightChannelKey(const char channel)
{
    for (uint8_t index = 0; index < static_cast<uint8_t>(LightChannels.size()); ++index)
    {
        if (channel == LightChannels[index])
        {
            return LightChannelNames[index];
        }
    }

    return LightChannelNames[3];
}

[[nodiscard]] inline char normalizeLightChannel(const char channel)
{
    if (channel >= 'a' && channel <= 'z')
    {
        return static_cast<char>(channel - ('a' - 'A'));
    }

    return channel;
}

[[nodiscard]] inline uint8_t oneWireCadenceToStoredValue(const OneWireCadence cadence)
{
    return static_cast<uint8_t>(cadence);
}

[[nodiscard]] inline OneWireCadence oneWireCadenceFromJson(const JsonVariantConst& json,
                                                           const OneWireCadence fallback = OneWireCadence::ThreeStep)
{
    if (json.is<uint8_t>() || json.is<uint16_t>() || json.is<uint32_t>() || json.is<int>())
    {
        const uint8_t storedValue = static_cast<uint8_t>(json.as<uint32_t>());
        if (storedValue == static_cast<uint8_t>(OneWireCadence::ThreeStep))
        {
            return OneWireCadence::ThreeStep;
        }

        if (storedValue == static_cast<uint8_t>(OneWireCadence::FourStep))
        {
            return OneWireCadence::FourStep;
        }
    }

    return fallback;
}

[[nodiscard]] inline OneWireTimingConfig defaultOneWireTimingForType(const std::string_view type)
{
    for (uint8_t index = 0; index < static_cast<uint8_t>(OneWireTimingEntries.size()); ++index)
    {
        if (type == OneWireTimingEntries[index].typeName)
        {
            return OneWireTimingEntries[index].timing;
        }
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
    timing.t0hNs = json[OutputJsonKeys::T0hNs] | timing.t0hNs;
    timing.t0lNs = json[OutputJsonKeys::T0lNs] | timing.t0lNs;
    timing.t1hNs = json[OutputJsonKeys::T1hNs] | timing.t1hNs;
    timing.t1lNs = json[OutputJsonKeys::T1lNs] | timing.t1lNs;
    timing.resetNs = json[OutputJsonKeys::ResetNs] | timing.resetNs;
    timing.cadence = oneWireCadenceFromJson(json[OutputJsonKeys::Cadence], timing.cadence);
    return timing;
}

inline void writeOneWireTimingJson(JsonObject& json, const OneWireTimingConfig& timing)
{
    json[OutputJsonKeys::T0hNs] = timing.t0hNs;
    json[OutputJsonKeys::T0lNs] = timing.t0lNs;
    json[OutputJsonKeys::T1hNs] = timing.t1hNs;
    json[OutputJsonKeys::T1lNs] = timing.t1lNs;
    json[OutputJsonKeys::ResetNs] = timing.resetNs;
    json[OutputJsonKeys::Cadence] = oneWireCadenceToStoredValue(timing.cadence);
}

[[nodiscard]] inline RenderStateConfigParameterValue renderStateParameterValueFromJson(const JsonVariantConst& json)
{
    if (json.is<bool>())
    {
        return json.as<bool>();
    }

    if (json.is<const char*>())
    {
        return std::string(json | "");
    }

    if (json.is<int8_t>() || json.is<int16_t>() || json.is<int32_t>() || json.is<int64_t>() || json.is<uint8_t>() ||
        json.is<uint16_t>() || json.is<uint32_t>())
    {
        return static_cast<int32_t>(json | 0);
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

[[nodiscard]] inline SegmentRunConfig parseSegmentRunConfig(const JsonObjectConst& json)
{
    SegmentRunConfig config;
    config.outputKey = json[SegmentJsonKeys::OutputKey] | "";
    config.physicalStart = json[SegmentJsonKeys::PhysicalStart] | 0U;
    config.physicalLength = json[SegmentJsonKeys::PhysicalLength] | 0U;
    return config;
}

inline void writeSegmentRunConfig(JsonObject& json, const SegmentRunConfig& config)
{
    json[SegmentJsonKeys::OutputKey] = config.outputKey.c_str();
    json[SegmentJsonKeys::PhysicalStart] = config.physicalStart;
    json[SegmentJsonKeys::PhysicalLength] = config.physicalLength;
}

[[nodiscard]] inline SegmentDefinitionConfig parseSegmentDefinitionConfig(const JsonObjectConst& json)
{
    SegmentDefinitionConfig config;
    config.title = json[SegmentJsonKeys::Title] | "";
    config.key = json[SegmentJsonKeys::Key] | "";

    JsonArrayConst runsJson = json[SegmentJsonKeys::Runs].as<JsonArrayConst>();
    config.runs.reserve(runsJson.size());
    for (JsonVariantConst runValue : runsJson)
    {
        config.runs.push_back(parseSegmentRunConfig(runValue.as<JsonObjectConst>()));
    }

    return config;
}

inline void writeSegmentDefinitionConfig(JsonObject& json, const SegmentDefinitionConfig& config)
{
    json[SegmentJsonKeys::Title] = config.title.c_str();
    json[SegmentJsonKeys::Key] = config.key.c_str();

    JsonArray runsJson = json[SegmentJsonKeys::Runs].to<JsonArray>();
    for (const SegmentRunConfig& run : config.runs)
    {
        JsonObject runJson = runsJson.add<JsonObject>();
        writeSegmentRunConfig(runJson, run);
    }
}

[[nodiscard]] inline StripOutputConfig parseStripOutputConfig(const JsonObjectConst& json)
{
    StripOutputConfig config;
    config.key = json[OutputJsonKeys::Key] | "";
    config.enabled = json[OutputJsonKeys::Enabled] | true;
    config.type = json[OutputJsonKeys::Type] | "Ws2812x";
    config.length = json[OutputJsonKeys::Length] | 1U;
    config.reversed = json[OutputJsonKeys::Reversed] | false;
    config.invertedOutput = json[OutputJsonKeys::InvertedOutput] | false;
    config.invertGamma = json[OutputJsonKeys::InvertGamma] | false;
    config.gammaMethod = json[OutputJsonKeys::GammaMethod] | "none";
    config.autoWhiteLevel = json[OutputJsonKeys::AutoWhiteLevel] | "none";
    config.colorOrder = json[OutputJsonKeys::ColorOrder] | "GRB";
    config.protocolColorModel = json[OutputJsonKeys::ProtocolColorModel] | "rgb";
    config.idleHigh = json[OutputJsonKeys::IdleHigh] | false;
    config.pioUnit = static_cast<uint8_t>(json[OutputJsonKeys::PioUnit] | 0);
    config.timing = defaultOneWireTimingForType(config.type);

    JsonObjectConst timingJson = json[OutputJsonKeys::Timing].as<JsonObjectConst>();
    config.timing = oneWireTimingFromJsonObject(timingJson, config.timing);

    if (!json[OutputJsonKeys::Pin].isNull())
    {
        config.pin = static_cast<uint8_t>(json[OutputJsonKeys::Pin].as<uint32_t>());
    }

    JsonArrayConst pinArray = json[OutputJsonKeys::Pins].as<JsonArrayConst>();
    if (!pinArray.isNull() && pinArray.size() == 2)
    {
        config.pins = std::array<uint8_t, 2>{static_cast<uint8_t>(pinArray[0].as<uint32_t>()),
                                             static_cast<uint8_t>(pinArray[1].as<uint32_t>())};
    }

    if (!json[OutputJsonKeys::FrequencyKHz].isNull())
    {
        config.frequencyKHz = json[OutputJsonKeys::FrequencyKHz].as<uint32_t>();
    }

    return config;
}

inline void writeStripOutputConfig(JsonObject& json, const StripOutputConfig& config)
{
    json[OutputJsonKeys::Kind] = outputKindToStoredValue(OutputKind::Strip);
    json[OutputJsonKeys::Key] = config.key.c_str();
    json[OutputJsonKeys::Enabled] = config.enabled;
    json[OutputJsonKeys::Type] = config.type.c_str();
    json[OutputJsonKeys::Length] = config.length;
    json[OutputJsonKeys::Reversed] = config.reversed;
    json[OutputJsonKeys::InvertedOutput] = config.invertedOutput;
    json[OutputJsonKeys::InvertGamma] = config.invertGamma;
    json[OutputJsonKeys::GammaMethod] = config.gammaMethod.c_str();
    json[OutputJsonKeys::AutoWhiteLevel] = config.autoWhiteLevel.c_str();
    json[OutputJsonKeys::ColorOrder] = config.colorOrder.c_str();
    json[OutputJsonKeys::ProtocolColorModel] = config.protocolColorModel.c_str();
    json[OutputJsonKeys::IdleHigh] = config.idleHigh;
    json[OutputJsonKeys::PioUnit] = config.pioUnit;

    JsonObject timingJson = json[OutputJsonKeys::Timing].to<JsonObject>();
    writeOneWireTimingJson(timingJson, config.timing);

    writeOptional(json, OutputJsonKeys::Pin, config.pin);
    if (config.pins.has_value())
    {
        JsonArray jsonPins = json[OutputJsonKeys::Pins].to<JsonArray>();
        jsonPins.add((*config.pins)[0]);
        jsonPins.add((*config.pins)[1]);
    }

    writeOptional(json, OutputJsonKeys::FrequencyKHz, config.frequencyKHz);
}

[[nodiscard]] inline LightOutputConfig parseLightOutputConfig(const JsonObjectConst& json)
{
    LightOutputConfig config;
    config.key = json[OutputJsonKeys::Key] | "";
    config.enabled = json[OutputJsonKeys::Enabled] | true;
    config.driver = json[OutputJsonKeys::Driver] | "pwm";
    config.providerId = json[OutputJsonKeys::ProviderId] | "";
    config.pixelBacked = json[OutputJsonKeys::PixelBacked] | false;

    JsonObjectConst channelPinsJson = json[OutputJsonKeys::ChannelPins].as<JsonObjectConst>();
    if (!channelPinsJson.isNull())
    {
        for (JsonPairConst channelPinEntry : channelPinsJson)
        {
            const char* channelKey = channelPinEntry.key().c_str();
            if (channelKey == nullptr || channelKey[0] == '\0' || channelPinEntry.value().isNull())
            {
                continue;
            }

            config.channelPins[normalizeLightChannel(channelKey[0])] =
                static_cast<uint8_t>(channelPinEntry.value().as<uint32_t>());
        }
    }

    return config;
}

[[nodiscard]] inline OutputConfig parseOutputConfig(const JsonObjectConst& json)
{
    const OutputKind parsedKind = outputKindFromJson(json[OutputJsonKeys::Kind]);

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

inline void writeLightOutputConfig(JsonObject& json, const LightOutputConfig& config)
{
    json[OutputJsonKeys::Kind] = outputKindToStoredValue(OutputKind::Light);
    json[OutputJsonKeys::Key] = config.key.c_str();
    json[OutputJsonKeys::Enabled] = config.enabled;
    json[OutputJsonKeys::Driver] = config.driver.c_str();
    json[OutputJsonKeys::PixelBacked] = config.pixelBacked;

    if (!config.providerId.empty())
    {
        json[OutputJsonKeys::ProviderId] = config.providerId.c_str();
    }

    JsonObject jsonChannelPins = json[OutputJsonKeys::ChannelPins].to<JsonObject>();
    for (const char channel : LightChannels)
    {
        const auto pinIterator = config.channelPins.find(channel);
        if (pinIterator != config.channelPins.end())
        {
            jsonChannelPins[lightChannelKey(channel)] = pinIterator->second;
        }
    }
}

inline void writeOutputConfig(JsonObject& json, const OutputConfig& config)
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
        config.value);
}

[[nodiscard]] inline RenderEffectParameterConfig parseRenderEffectParameterConfig(const JsonObjectConst& json)
{
    RenderEffectParameterConfig config;
    config.id = json[RenderStateJsonKeys::Id] | "";
    config.value = renderStateParameterValueFromJson(json[RenderStateJsonKeys::Value].as<JsonVariantConst>());
    return config;
}

inline void writeRenderEffectParameterConfig(JsonObject& json, const RenderEffectParameterConfig& config)
{
    json[RenderStateJsonKeys::Id] = config.id.c_str();
    writeRenderStateParameterValue(json, RenderStateJsonKeys::Value, config.value);
}

[[nodiscard]] inline RenderEffectStageConfig parseRenderEffectStageConfig(const JsonObjectConst& json)
{
    RenderEffectStageConfig config;
    config.effectId = json[RenderStateJsonKeys::EffectId] | "";
    config.enabled = json[RenderStateJsonKeys::Enabled].isNull()
                         ? true
                         : static_cast<bool>(json[RenderStateJsonKeys::Enabled] | true);

    JsonArrayConst parametersJson = json[RenderStateJsonKeys::Parameters].as<JsonArrayConst>();
    config.parameters.reserve(parametersJson.size());
    for (JsonVariantConst parameterValue : parametersJson)
    {
        config.parameters.push_back(parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
    }

    return config;
}

inline void writeRenderEffectStageConfig(JsonObject& json, const RenderEffectStageConfig& config)
{
    json[RenderStateJsonKeys::EffectId] = config.effectId.c_str();
    json[RenderStateJsonKeys::Enabled] = config.enabled;

    JsonArray parametersJson = json[RenderStateJsonKeys::Parameters].to<JsonArray>();
    for (const RenderEffectParameterConfig& parameter : config.parameters)
    {
        JsonObject parameterJson = parametersJson.add<JsonObject>();
        writeRenderEffectParameterConfig(parameterJson, parameter);
    }
}

[[nodiscard]] inline SegmentRenderStateConfig parseSegmentRenderStateConfig(const JsonObjectConst& json)
{
    SegmentRenderStateConfig config;
    config.segmentKey = json[RenderStateJsonKeys::SegmentKey] | "";

    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    const JsonVariantConst renderModeJson = json[RenderStateJsonKeys::RenderMode].as<JsonVariantConst>();
    if (renderModeJson.is<uint8_t>() || renderModeJson.is<uint16_t>() || renderModeJson.is<uint32_t>() ||
        renderModeJson.is<int>())
    {
        const uint8_t storedValue = static_cast<uint8_t>(renderModeJson.as<uint32_t>());
        if (storedValue <= static_cast<uint8_t>(SegmentRenderMode::External))
        {
            renderMode = static_cast<SegmentRenderMode>(storedValue);
        }
        else
        {
            renderMode =
                (json[RenderStateJsonKeys::Enabled] | true) ? SegmentRenderMode::Effect : SegmentRenderMode::Off;
        }
    }
    else if (!tryParseSegmentRenderMode(renderModeJson | "", renderMode))
    {
        renderMode = (json[RenderStateJsonKeys::Enabled] | true) ? SegmentRenderMode::Effect : SegmentRenderMode::Off;
    }

    config.renderMode = renderMode;
    config.paletteSource = paletteSourceFromJsonValue(json[RenderStateJsonKeys::PaletteSource]);

    JsonArrayConst paletteParametersJson = json[RenderStateJsonKeys::PaletteParameters].as<JsonArrayConst>();
    config.paletteParameters.reserve(paletteParametersJson.size());
    for (JsonVariantConst parameterValue : paletteParametersJson)
    {
        config.paletteParameters.push_back(parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
    }

    if (json[RenderStateJsonKeys::EffectStages].is<JsonArrayConst>())
    {
        JsonArrayConst stagesJson = json[RenderStateJsonKeys::EffectStages].as<JsonArrayConst>();
        config.effectStages.reserve(stagesJson.size());
        for (JsonVariantConst stageValue : stagesJson)
        {
            config.effectStages.push_back(parseRenderEffectStageConfig(stageValue.as<JsonObjectConst>()));
        }
    }
    else
    {
        RenderEffectStageConfig baseStage;
        baseStage.effectId = json[RenderStateJsonKeys::EffectId] | "";

        JsonArrayConst parametersJson = json[RenderStateJsonKeys::EffectParameters].as<JsonArrayConst>();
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
        overlayStage.effectId = json[RenderStateJsonKeys::OverlayId] | "";

        JsonArrayConst overlayParametersJson = json[RenderStateJsonKeys::OverlayParameters].as<JsonArrayConst>();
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
    json[RenderStateJsonKeys::SegmentKey] = config.segmentKey.c_str();
    json[RenderStateJsonKeys::RenderMode] = static_cast<uint8_t>(config.renderMode);
    json[RenderStateJsonKeys::PaletteSource] = config.paletteSource.c_str();

    JsonArray paletteParametersJson = json[RenderStateJsonKeys::PaletteParameters].to<JsonArray>();
    for (const RenderPaletteParameterConfig& parameter : config.paletteParameters)
    {
        JsonObject parameterJson = paletteParametersJson.add<JsonObject>();
        writeRenderEffectParameterConfig(parameterJson, parameter);
    }

    JsonArray effectStagesJson = json[RenderStateJsonKeys::EffectStages].to<JsonArray>();
    for (const RenderEffectStageConfig& effectStage : config.effectStages)
    {
        JsonObject effectStageJson = effectStagesJson.add<JsonObject>();
        writeRenderEffectStageConfig(effectStageJson, effectStage);
    }
}

} // namespace RenderingManagerSerialization::Detail

} // namespace PicoLED
