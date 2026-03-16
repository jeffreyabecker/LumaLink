#pragma once

#include <ArduinoJson.h>

#include <array>
#include <concepts>
#include <cstdint>
#include <optional>
#include <string_view>
#include <type_traits>
#include <vector>

#include "config/RenderingConfigs.h"
#include "kernel/ConfigurationManager.h"
#include "render/PaletteDefinitions.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingManagerSerialization::Detail
{

static constexpr std::string_view OutputsDocumentKey = "outputs.msgpack";
static constexpr std::string_view SegmentDocumentKey = "segments.msgpack";
static constexpr std::string_view RenderStateDocumentKey = "render-state.msgpack";

namespace SegmentJsonKeys
{
static constexpr std::string_view OutputKey = "out";
static constexpr std::string_view PhysicalStart = "ps";
static constexpr std::string_view PhysicalLength = "pl";
static constexpr std::string_view Title = "ttl";
static constexpr std::string_view Key = "id";
static constexpr std::string_view Runs = "runs";
static constexpr std::string_view Segments = "segs";
} // namespace SegmentJsonKeys

namespace OutputJsonKeys
{
static constexpr std::string_view Kind = "kd";
static constexpr std::string_view Key = "id";
static constexpr std::string_view Enabled = "en";
static constexpr std::string_view Type = "tp";
static constexpr std::string_view Length = "len";
static constexpr std::string_view Reversed = "rev";
static constexpr std::string_view InvertedOutput = "inv";
static constexpr std::string_view InvertGamma = "igm";
static constexpr std::string_view GammaMethod = "gam";
static constexpr std::string_view AutoWhiteLevel = "awl";
static constexpr std::string_view ColorOrder = "ord";
static constexpr std::string_view ProtocolColorModel = "pcm";
static constexpr std::string_view Timing = "tim";
static constexpr std::string_view IdleHigh = "idh";
static constexpr std::string_view Pin = "pin";
static constexpr std::string_view Pins = "pins";
static constexpr std::string_view PioUnit = "pio";
static constexpr std::string_view FrequencyKHz = "freq";
static constexpr std::string_view Driver = "drv";
static constexpr std::string_view ProviderId = "prov";
static constexpr std::string_view ChannelPins = "chan";
static constexpr std::string_view PixelBacked = "px";
static constexpr std::string_view T0hNs = "tah";
static constexpr std::string_view T0lNs = "tal";
static constexpr std::string_view T1hNs = "tbh";
static constexpr std::string_view T1lNs = "tbl";
static constexpr std::string_view ResetNs = "rst";
static constexpr std::string_view Cadence = "cad";
static constexpr std::string_view Outputs = "outs";
} // namespace OutputJsonKeys

namespace RenderStateJsonKeys
{
static constexpr std::string_view Id = "id";
static constexpr std::string_view Value = "val";
static constexpr std::string_view EffectId = "eid";
static constexpr std::string_view Enabled = "en";
static constexpr std::string_view Parameters = "prm";
static constexpr std::string_view SegmentKey = "seg";
static constexpr std::string_view RenderMode = "rm";
static constexpr std::string_view PaletteSource = "pal";
static constexpr std::string_view PaletteParameters = "pp";
static constexpr std::string_view EffectStages = "stg";
static constexpr std::string_view EffectParameters = "ep";
static constexpr std::string_view OverlayId = "oid";
static constexpr std::string_view OverlayParameters = "op";
static constexpr std::string_view Segments = "segs";
} // namespace RenderStateJsonKeys

static constexpr std::array<char, 5> LightChannels = {'R', 'G', 'B', 'W', 'C'};
static constexpr std::array<std::string_view, 5> LightChannelNames = {"r", "g", "b", "w", "c"};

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
            return LightChannelNames[index].data();
        }
    }

    return LightChannelNames[3].data();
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
    timing.t0hNs = json[OutputJsonKeys::T0hNs.data()] | timing.t0hNs;
    timing.t0lNs = json[OutputJsonKeys::T0lNs.data()] | timing.t0lNs;
    timing.t1hNs = json[OutputJsonKeys::T1hNs.data()] | timing.t1hNs;
    timing.t1lNs = json[OutputJsonKeys::T1lNs.data()] | timing.t1lNs;
    timing.resetNs = json[OutputJsonKeys::ResetNs.data()] | timing.resetNs;
    timing.cadence = oneWireCadenceFromJson(json[OutputJsonKeys::Cadence.data()], timing.cadence);
    return timing;
}

inline void writeOneWireTimingJson(JsonObject& json, const OneWireTimingConfig& timing)
{
    json[OutputJsonKeys::T0hNs.data()] = timing.t0hNs;
    json[OutputJsonKeys::T0lNs.data()] = timing.t0lNs;
    json[OutputJsonKeys::T1hNs.data()] = timing.t1hNs;
    json[OutputJsonKeys::T1lNs.data()] = timing.t1lNs;
    json[OutputJsonKeys::ResetNs.data()] = timing.resetNs;
    json[OutputJsonKeys::Cadence.data()] = oneWireCadenceToStoredValue(timing.cadence);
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
    config.outputKey = json[SegmentJsonKeys::OutputKey.data()] | "";
    config.physicalStart = json[SegmentJsonKeys::PhysicalStart.data()] | 0U;
    config.physicalLength = json[SegmentJsonKeys::PhysicalLength.data()] | 0U;
    return config;
}

inline void writeSegmentRunConfig(JsonObject& json, const SegmentRunConfig& config)
{
    json[SegmentJsonKeys::OutputKey.data()] = config.outputKey.c_str();
    json[SegmentJsonKeys::PhysicalStart.data()] = config.physicalStart;
    json[SegmentJsonKeys::PhysicalLength.data()] = config.physicalLength;
}

[[nodiscard]] inline SegmentDefinitionConfig parseSegmentDefinitionConfig(const JsonObjectConst& json)
{
    SegmentDefinitionConfig config;
    config.title = json[SegmentJsonKeys::Title.data()] | "";
    config.key = json[SegmentJsonKeys::Key.data()] | "";

    JsonArrayConst runsJson = json[SegmentJsonKeys::Runs.data()].as<JsonArrayConst>();
    config.runs.reserve(runsJson.size());
    for (JsonVariantConst runValue : runsJson)
    {
        config.runs.push_back(parseSegmentRunConfig(runValue.as<JsonObjectConst>()));
    }

    return config;
}

inline void writeSegmentDefinitionConfig(JsonObject& json, const SegmentDefinitionConfig& config)
{
    json[SegmentJsonKeys::Title.data()] = config.title.c_str();
    json[SegmentJsonKeys::Key.data()] = config.key.c_str();

    JsonArray runsJson = json[SegmentJsonKeys::Runs.data()].to<JsonArray>();
    for (const SegmentRunConfig& run : config.runs)
    {
        JsonObject runJson = runsJson.add<JsonObject>();
        writeSegmentRunConfig(runJson, run);
    }
}

[[nodiscard]] inline StripOutputConfig parseStripOutputConfig(const JsonObjectConst& json)
{
    StripOutputConfig config;
    config.key = json[OutputJsonKeys::Key.data()] | "";
    config.enabled = json[OutputJsonKeys::Enabled.data()] | true;
    config.type = json[OutputJsonKeys::Type.data()] | "Ws2812x";
    config.length = json[OutputJsonKeys::Length.data()] | 1U;
    config.reversed = json[OutputJsonKeys::Reversed.data()] | false;
    config.invertedOutput = json[OutputJsonKeys::InvertedOutput.data()] | false;
    config.invertGamma = json[OutputJsonKeys::InvertGamma.data()] | false;
    config.gammaMethod = json[OutputJsonKeys::GammaMethod.data()] | "none";
    config.autoWhiteLevel = json[OutputJsonKeys::AutoWhiteLevel.data()] | "none";
    config.colorOrder = json[OutputJsonKeys::ColorOrder.data()] | "GRB";
    config.protocolColorModel = json[OutputJsonKeys::ProtocolColorModel.data()] | "rgb";
    config.idleHigh = json[OutputJsonKeys::IdleHigh.data()] | false;
    config.pioUnit = static_cast<uint8_t>(json[OutputJsonKeys::PioUnit.data()] | 0);
    config.timing = defaultOneWireTimingForType(config.type);

    JsonObjectConst timingJson = json[OutputJsonKeys::Timing.data()].as<JsonObjectConst>();
    config.timing = oneWireTimingFromJsonObject(timingJson, config.timing);

    if (!json[OutputJsonKeys::Pin.data()].isNull())
    {
        config.pin = static_cast<uint8_t>(json[OutputJsonKeys::Pin.data()].as<uint32_t>());
    }

    JsonArrayConst pinArray = json[OutputJsonKeys::Pins.data()].as<JsonArrayConst>();
    if (!pinArray.isNull() && pinArray.size() == 2)
    {
        config.pins = std::array<uint8_t, 2>{static_cast<uint8_t>(pinArray[0].as<uint32_t>()),
                                             static_cast<uint8_t>(pinArray[1].as<uint32_t>())};
    }

    if (!json[OutputJsonKeys::FrequencyKHz.data()].isNull())
    {
        config.frequencyKHz = json[OutputJsonKeys::FrequencyKHz.data()].as<uint32_t>();
    }

    return config;
}

inline void writeStripOutputConfig(JsonObject& json, const StripOutputConfig& config)
{
    json[OutputJsonKeys::Kind.data()] = outputKindToStoredValue(OutputKind::Strip);
    json[OutputJsonKeys::Key.data()] = config.key.c_str();
    json[OutputJsonKeys::Enabled.data()] = config.enabled;
    json[OutputJsonKeys::Type.data()] = config.type.c_str();
    json[OutputJsonKeys::Length.data()] = config.length;
    json[OutputJsonKeys::Reversed.data()] = config.reversed;
    json[OutputJsonKeys::InvertedOutput.data()] = config.invertedOutput;
    json[OutputJsonKeys::InvertGamma.data()] = config.invertGamma;
    json[OutputJsonKeys::GammaMethod.data()] = config.gammaMethod.c_str();
    json[OutputJsonKeys::AutoWhiteLevel.data()] = config.autoWhiteLevel.c_str();
    json[OutputJsonKeys::ColorOrder.data()] = config.colorOrder.c_str();
    json[OutputJsonKeys::ProtocolColorModel.data()] = config.protocolColorModel.c_str();
    json[OutputJsonKeys::IdleHigh.data()] = config.idleHigh;
    json[OutputJsonKeys::PioUnit.data()] = config.pioUnit;

    JsonObject timingJson = json[OutputJsonKeys::Timing.data()].to<JsonObject>();
    writeOneWireTimingJson(timingJson, config.timing);

    writeOptional(json, OutputJsonKeys::Pin.data(), config.pin);
    if (config.pins.has_value())
    {
        JsonArray jsonPins = json[OutputJsonKeys::Pins.data()].to<JsonArray>();
        jsonPins.add((*config.pins)[0]);
        jsonPins.add((*config.pins)[1]);
    }

    writeOptional(json, OutputJsonKeys::FrequencyKHz.data(), config.frequencyKHz);
}

[[nodiscard]] inline LightOutputConfig parseLightOutputConfig(const JsonObjectConst& json)
{
    LightOutputConfig config;
    config.key = json[OutputJsonKeys::Key.data()] | "";
    config.enabled = json[OutputJsonKeys::Enabled.data()] | true;
    config.driver = json[OutputJsonKeys::Driver.data()] | "pwm";
    config.providerId = json[OutputJsonKeys::ProviderId.data()] | "";
    config.pixelBacked = json[OutputJsonKeys::PixelBacked.data()] | false;

    JsonObjectConst channelPinsJson = json[OutputJsonKeys::ChannelPins.data()].as<JsonObjectConst>();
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
    const OutputKind parsedKind = outputKindFromJson(json[OutputJsonKeys::Kind.data()]);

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
    json[OutputJsonKeys::Kind.data()] = outputKindToStoredValue(OutputKind::Light);
    json[OutputJsonKeys::Key.data()] = config.key.c_str();
    json[OutputJsonKeys::Enabled.data()] = config.enabled;
    json[OutputJsonKeys::Driver.data()] = config.driver.c_str();
    json[OutputJsonKeys::PixelBacked.data()] = config.pixelBacked;

    if (!config.providerId.empty())
    {
        json[OutputJsonKeys::ProviderId.data()] = config.providerId.c_str();
    }

    JsonObject jsonChannelPins = json[OutputJsonKeys::ChannelPins.data()].to<JsonObject>();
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
    config.id = json[RenderStateJsonKeys::Id.data()] | "";
    config.value = renderStateParameterValueFromJson(json[RenderStateJsonKeys::Value.data()].as<JsonVariantConst>());
    return config;
}

inline void writeRenderEffectParameterConfig(JsonObject& json, const RenderEffectParameterConfig& config)
{
    json[RenderStateJsonKeys::Id.data()] = config.id.c_str();
    writeRenderStateParameterValue(json, RenderStateJsonKeys::Value.data(), config.value);
}

[[nodiscard]] inline RenderEffectStageConfig parseRenderEffectStageConfig(const JsonObjectConst& json)
{
    RenderEffectStageConfig config;
    config.effectId = json[RenderStateJsonKeys::EffectId.data()] | "";
    config.enabled = json[RenderStateJsonKeys::Enabled.data()].isNull()
                         ? true
                         : static_cast<bool>(json[RenderStateJsonKeys::Enabled.data()] | true);

    JsonArrayConst parametersJson = json[RenderStateJsonKeys::Parameters.data()].as<JsonArrayConst>();
    config.parameters.reserve(parametersJson.size());
    for (JsonVariantConst parameterValue : parametersJson)
    {
        config.parameters.push_back(parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
    }

    return config;
}

inline void writeRenderEffectStageConfig(JsonObject& json, const RenderEffectStageConfig& config)
{
    json[RenderStateJsonKeys::EffectId.data()] = config.effectId.c_str();
    json[RenderStateJsonKeys::Enabled.data()] = config.enabled;

    JsonArray parametersJson = json[RenderStateJsonKeys::Parameters.data()].to<JsonArray>();
    for (const RenderEffectParameterConfig& parameter : config.parameters)
    {
        JsonObject parameterJson = parametersJson.add<JsonObject>();
        writeRenderEffectParameterConfig(parameterJson, parameter);
    }
}

[[nodiscard]] inline SegmentRenderStateConfig parseSegmentRenderStateConfig(const JsonObjectConst& json)
{
    SegmentRenderStateConfig config;
    config.segmentKey = json[RenderStateJsonKeys::SegmentKey.data()] | "";

    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    const JsonVariantConst renderModeJson = json[RenderStateJsonKeys::RenderMode.data()].as<JsonVariantConst>();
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
                (json[RenderStateJsonKeys::Enabled.data()] | true) ? SegmentRenderMode::Effect : SegmentRenderMode::Off;
        }
    }
    else if (!tryParseSegmentRenderMode(renderModeJson | "", renderMode))
    {
        renderMode =
            (json[RenderStateJsonKeys::Enabled.data()] | true) ? SegmentRenderMode::Effect : SegmentRenderMode::Off;
    }

    config.renderMode = renderMode;
    config.paletteSource = paletteSourceFromJsonValue(json[RenderStateJsonKeys::PaletteSource.data()]);

    JsonArrayConst paletteParametersJson = json[RenderStateJsonKeys::PaletteParameters.data()].as<JsonArrayConst>();
    config.paletteParameters.reserve(paletteParametersJson.size());
    for (JsonVariantConst parameterValue : paletteParametersJson)
    {
        config.paletteParameters.push_back(parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
    }

    if (json[RenderStateJsonKeys::EffectStages.data()].is<JsonArrayConst>())
    {
        JsonArrayConst stagesJson = json[RenderStateJsonKeys::EffectStages.data()].as<JsonArrayConst>();
        config.effectStages.reserve(stagesJson.size());
        for (JsonVariantConst stageValue : stagesJson)
        {
            config.effectStages.push_back(parseRenderEffectStageConfig(stageValue.as<JsonObjectConst>()));
        }
    }
    else
    {
        RenderEffectStageConfig baseStage;
        baseStage.effectId = json[RenderStateJsonKeys::EffectId.data()] | "";

        JsonArrayConst parametersJson = json[RenderStateJsonKeys::EffectParameters.data()].as<JsonArrayConst>();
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
        overlayStage.effectId = json[RenderStateJsonKeys::OverlayId.data()] | "";

        JsonArrayConst overlayParametersJson = json[RenderStateJsonKeys::OverlayParameters.data()].as<JsonArrayConst>();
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
    json[RenderStateJsonKeys::SegmentKey.data()] = config.segmentKey.c_str();
    json[RenderStateJsonKeys::RenderMode.data()] = static_cast<uint8_t>(config.renderMode);
    json[RenderStateJsonKeys::PaletteSource.data()] = config.paletteSource.c_str();

    JsonArray paletteParametersJson = json[RenderStateJsonKeys::PaletteParameters.data()].to<JsonArray>();
    for (const RenderPaletteParameterConfig& parameter : config.paletteParameters)
    {
        JsonObject parameterJson = paletteParametersJson.add<JsonObject>();
        writeRenderEffectParameterConfig(parameterJson, parameter);
    }

    JsonArray effectStagesJson = json[RenderStateJsonKeys::EffectStages.data()].to<JsonArray>();
    for (const RenderEffectStageConfig& effectStage : config.effectStages)
    {
        JsonObject effectStageJson = effectStagesJson.add<JsonObject>();
        writeRenderEffectStageConfig(effectStageJson, effectStage);
    }
}

} // namespace RenderingManagerSerialization::Detail

namespace RenderingManagerSerialization
{

template <IsJsonSerializable T>
[[nodiscard]] inline T readConfigDocument(ConfigurationManager& configurationManager,
                                          const std::string_view documentKey, const T& defaultValue = T{})
{
    const ConfigDocument document = configurationManager.readDocument(documentKey);
    if (!document.exists || document.content.empty())
    {
        return defaultValue;
    }

    JsonDocument jsonDocument;
    const DeserializationError error =
        deserializeMsgPack(jsonDocument, document.content.data(), document.content.size());
    if (error)
    {
        return defaultValue;
    }

    const JsonObjectConst json = jsonDocument.as<JsonObjectConst>();
    if (json.isNull() || json.size() == 0)
    {
        return defaultValue;
    }

    return fromJsonObject<T>(json);
}

template <IsJsonSerializable T>
[[nodiscard]] inline bool writeConfigDocument(ConfigurationManager& configurationManager,
                                              const std::string_view documentKey, const T& config)
{
    JsonDocument jsonDocument = toJsonDocument(config);
    const size_t contentSize = measureMsgPack(jsonDocument);
    std::vector<uint8_t> content(contentSize);
    const size_t bytesWritten = serializeMsgPack(jsonDocument, content.data(), content.size());
    if (bytesWritten != content.size())
    {
        return false;
    }

    return configurationManager.writeDocument(documentKey, std::span<const uint8_t>(content.data(), content.size()));
}

} // namespace RenderingManagerSerialization

template <> struct JsonContractTraits<SegmentRunConfig>
{
    [[nodiscard]] static SegmentRunConfig fromJsonObject(const JsonObjectConst& json)
    {
        return RenderingManagerSerialization::Detail::parseSegmentRunConfig(json);
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const SegmentRunConfig& config)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingManagerSerialization::Detail::writeSegmentRunConfig(json, config);
        return document;
    }
};

template <> struct JsonContractTraits<SegmentDefinitionConfig>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object"})json";

    [[nodiscard]] static SegmentDefinitionConfig fromJsonObject(const JsonObjectConst& json)
    {
        return RenderingManagerSerialization::Detail::parseSegmentDefinitionConfig(json);
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const SegmentDefinitionConfig& config)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingManagerSerialization::Detail::writeSegmentDefinitionConfig(json, config);
        return document;
    }
};

template <> struct JsonContractTraits<SegmentConfig>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segs"],"properties":{"segs":{"type":"array","items":{"type":"object"}}}})json";

    [[nodiscard]] static SegmentConfig fromJsonObject(const JsonObjectConst& json)
    {
        SegmentConfig config;
        JsonArrayConst segmentsJson =
            json[RenderingManagerSerialization::Detail::SegmentJsonKeys::Segments.data()].as<JsonArrayConst>();
        config.segments.reserve(segmentsJson.size());
        for (JsonVariantConst segmentValue : segmentsJson)
        {
            config.segments.push_back(RenderingManagerSerialization::Detail::parseSegmentDefinitionConfig(
                segmentValue.as<JsonObjectConst>()));
        }
        return config;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const SegmentConfig& config)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        JsonArray segmentsJson =
            json[RenderingManagerSerialization::Detail::SegmentJsonKeys::Segments.data()].to<JsonArray>();
        for (const SegmentDefinitionConfig& segment : config.segments)
        {
            JsonObject segmentJson = segmentsJson.add<JsonObject>();
            RenderingManagerSerialization::Detail::writeSegmentDefinitionConfig(segmentJson, segment);
        }
        return document;
    }
};

template <> struct JsonContractTraits<StripOutputConfig>
{
    [[nodiscard]] static StripOutputConfig fromJsonObject(const JsonObjectConst& json)
    {
        return RenderingManagerSerialization::Detail::parseStripOutputConfig(json);
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const StripOutputConfig& config)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingManagerSerialization::Detail::writeStripOutputConfig(json, config);
        return document;
    }
};

template <> struct JsonContractTraits<LightOutputConfig>
{
    [[nodiscard]] static LightOutputConfig fromJsonObject(const JsonObjectConst& json)
    {
        return RenderingManagerSerialization::Detail::parseLightOutputConfig(json);
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const LightOutputConfig& config)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingManagerSerialization::Detail::writeLightOutputConfig(json, config);
        return document;
    }
};

template <> struct JsonContractTraits<OutputConfig>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object"})json";

    [[nodiscard]] static OutputConfig fromJsonObject(const JsonObjectConst& json)
    {
        return RenderingManagerSerialization::Detail::parseOutputConfig(json);
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const OutputConfig& config)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();

        RenderingManagerSerialization::Detail::writeOutputConfig(json, config);

        return document;
    }
};

template <> struct JsonContractTraits<OutputsConfig>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["outs"],"properties":{"outs":{"type":"array","items":{"type":"object"}}}})json";

    [[nodiscard]] static OutputsConfig fromJsonObject(const JsonObjectConst& json)
    {
        OutputsConfig config;
        JsonArrayConst outputsJson =
            json[RenderingManagerSerialization::Detail::OutputJsonKeys::Outputs.data()].as<JsonArrayConst>();
        config.outputs.reserve(outputsJson.size());
        for (JsonVariantConst outputValue : outputsJson)
        {
            config.outputs.push_back(
                RenderingManagerSerialization::Detail::parseOutputConfig(outputValue.as<JsonObjectConst>()));
        }
        return config;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const OutputsConfig& config)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        JsonArray outputsJson =
            json[RenderingManagerSerialization::Detail::OutputJsonKeys::Outputs.data()].to<JsonArray>();
        for (const OutputConfig& output : config.outputs)
        {
            JsonObject outputJson = outputsJson.add<JsonObject>();
            RenderingManagerSerialization::Detail::writeOutputConfig(outputJson, output);
        }
        return document;
    }
};

template <> struct JsonContractTraits<RenderEffectParameterConfig>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object"})json";

    [[nodiscard]] static RenderEffectParameterConfig fromJsonObject(const JsonObjectConst& json)
    {
        return RenderingManagerSerialization::Detail::parseRenderEffectParameterConfig(json);
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderEffectParameterConfig& config)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingManagerSerialization::Detail::writeRenderEffectParameterConfig(json, config);
        return document;
    }
};

template <> struct JsonContractTraits<RenderEffectStageConfig>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object"})json";

    [[nodiscard]] static RenderEffectStageConfig fromJsonObject(const JsonObjectConst& json)
    {
        return RenderingManagerSerialization::Detail::parseRenderEffectStageConfig(json);
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderEffectStageConfig& config)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingManagerSerialization::Detail::writeRenderEffectStageConfig(json, config);
        return document;
    }
};

template <> struct JsonContractTraits<SegmentRenderStateConfig>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object"})json";

    [[nodiscard]] static SegmentRenderStateConfig fromJsonObject(const JsonObjectConst& json)
    {
        return RenderingManagerSerialization::Detail::parseSegmentRenderStateConfig(json);
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const SegmentRenderStateConfig& config)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        RenderingManagerSerialization::Detail::writeSegmentRenderStateConfig(json, config);
        return document;
    }
};

template <> struct JsonContractTraits<RenderStateConfig>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segs"],"properties":{"segs":{"type":"array","items":{"type":"object"}}}})json";

    [[nodiscard]] static RenderStateConfig fromJsonObject(const JsonObjectConst& json)
    {
        RenderStateConfig config;
        JsonArrayConst segmentsJson =
            json[RenderingManagerSerialization::Detail::RenderStateJsonKeys::Segments.data()].as<JsonArrayConst>();
        config.segments.reserve(segmentsJson.size());
        for (JsonVariantConst segmentValue : segmentsJson)
        {
            config.segments.push_back(RenderingManagerSerialization::Detail::parseSegmentRenderStateConfig(
                segmentValue.as<JsonObjectConst>()));
        }
        return config;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const RenderStateConfig& config)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        JsonArray segmentsJson =
            json[RenderingManagerSerialization::Detail::RenderStateJsonKeys::Segments.data()].to<JsonArray>();
        for (const SegmentRenderStateConfig& segment : config.segments)
        {
            JsonObject segmentJson = segmentsJson.add<JsonObject>();
            RenderingManagerSerialization::Detail::writeSegmentRenderStateConfig(segmentJson, segment);
        }
        return document;
    }
};

} // namespace PicoLED