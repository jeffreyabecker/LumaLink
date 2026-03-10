#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include <array>
#include <optional>
#include <variant>
#include <vector>

namespace PicoLED
{

enum class OutputKind : uint8_t
{
    Strip,
    Light,
    AggregateStrip,
};

enum class LightType : uint8_t
{
    Switch,
    Dimmer,
    Cct,
    Rgb,
    Rgbw,
};

namespace Detail
{

[[nodiscard]] inline const char* outputKindToString(const OutputKind kind)
{
    switch (kind)
    {
        case OutputKind::Strip:
            return "strip";
        case OutputKind::Light:
            return "light";
        case OutputKind::AggregateStrip:
            return "aggregateStrip";
    }

    return "strip";
}

[[nodiscard]] inline OutputKind outputKindFromString(const String& kind)
{
    if (kind == "light")
    {
        return OutputKind::Light;
    }

    if (kind == "aggregateStrip")
    {
        return OutputKind::AggregateStrip;
    }

    return OutputKind::Strip;
}

[[nodiscard]] inline const char* lightTypeToString(const LightType type)
{
    switch (type)
    {
        case LightType::Switch:
            return "switch";
        case LightType::Dimmer:
            return "dimmer";
        case LightType::Cct:
            return "cct";
        case LightType::Rgb:
            return "rgb";
        case LightType::Rgbw:
            return "rgbw";
    }

    return "dimmer";
}

[[nodiscard]] inline LightType lightTypeFromString(const String& type)
{
    if (type == "switch")
    {
        return LightType::Switch;
    }

    if (type == "cct")
    {
        return LightType::Cct;
    }

    if (type == "rgb")
    {
        return LightType::Rgb;
    }

    if (type == "rgbw")
    {
        return LightType::Rgbw;
    }

    return LightType::Dimmer;
}

template <typename TValue> void writeOptional(JsonObject& json, const char* key, const std::optional<TValue>& value)
{
    if (value.has_value())
    {
        json[key] = *value;
    }
}

} // namespace Detail

struct StripOutputConfig
{
    String key;
    bool enabled = true;
    String type = "Ws2812x";
    uint32_t length = 1;
    bool reversed = false;
    bool invertedOutput = false;
    bool invertGamma = false;
    String gammaMethod = "none";
    String autoWhiteLevel = "none";
    String colorOrder = "GRB";
    String protocolColorModel = "rgb";
    String timingProfile = "generic800";
    bool idleHigh = false;
    std::optional<uint8_t> pin;
    std::optional<std::array<uint8_t, 2>> pins;
    uint8_t pioUnit = 0;
    std::optional<uint32_t> frequencyKHz;

    [[nodiscard]] static StripOutputConfig fromJsonObject(const JsonObjectConst& json)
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
        config.timingProfile = json["timingProfile"] | "generic800";
        config.idleHigh = json["idleHigh"] | false;
        config.pioUnit = static_cast<uint8_t>(json["pioUnit"] | 0);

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

    void writeJsonObject(JsonObject& json) const
    {
        json["kind"] = Detail::outputKindToString(OutputKind::Strip);
        json["key"] = key.c_str();
        json["enabled"] = enabled;
        json["type"] = type.c_str();
        json["length"] = length;
        json["reversed"] = reversed;
        json["invertedOutput"] = invertedOutput;
        json["invertGamma"] = invertGamma;
        json["gammaMethod"] = gammaMethod.c_str();
        json["autoWhiteLevel"] = autoWhiteLevel.c_str();
        json["colorOrder"] = colorOrder.c_str();
        json["protocolColorModel"] = protocolColorModel.c_str();
        json["timingProfile"] = timingProfile.c_str();
        json["idleHigh"] = idleHigh;
        json["pioUnit"] = pioUnit;

        Detail::writeOptional(json, "pin", pin);
        if (pins.has_value())
        {
            JsonArray jsonPins = json["pins"].to<JsonArray>();
            jsonPins.add((*pins)[0]);
            jsonPins.add((*pins)[1]);
        }
        Detail::writeOptional(json, "frequencyKHz", frequencyKHz);
    }
};

struct LightOutputConfig
{
    String key;
    bool enabled = true;
    LightType lightType = LightType::Dimmer;
    String providerId;
    std::vector<uint8_t> pins;
    bool pixelBacked = false;

    [[nodiscard]] static LightOutputConfig fromJsonObject(const JsonObjectConst& json)
    {
        LightOutputConfig config;
        config.key = json["key"] | "";
        config.enabled = json["enabled"] | true;
        config.lightType = Detail::lightTypeFromString(json["lightType"] | "dimmer");
        config.providerId = json["providerId"] | "";
        config.pixelBacked = json["pixelBacked"] | false;

        if (!json["pin"].isNull())
        {
            config.pins.emplace_back(static_cast<uint8_t>(json["pin"].as<uint32_t>()));
        }

        JsonArrayConst pinArray = json["pins"].as<JsonArrayConst>();
        if (!pinArray.isNull())
        {
            config.pins.clear();

            for (JsonVariantConst pinValue : pinArray)
            {
                config.pins.emplace_back(static_cast<uint8_t>(pinValue.as<uint32_t>()));
            }
        }

        return config;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["kind"] = Detail::outputKindToString(OutputKind::Light);
        json["key"] = key.c_str();
        json["enabled"] = enabled;
        json["lightType"] = Detail::lightTypeToString(lightType);
        json["pixelBacked"] = pixelBacked;

        if (providerId.length() > 0)
        {
            json["providerId"] = providerId.c_str();
        }

        if (pins.size() == 1)
        {
            json["pin"] = pins.front();
        }
        else if (!pins.empty())
        {
            JsonArray jsonPins = json["pins"].to<JsonArray>();
            for (const uint8_t pinValue : pins)
            {
                jsonPins.add(pinValue);
            }
        }
    }
};

struct AggregateStripOutputConfig
{
    String key;
    bool enabled = true;
    std::vector<String> members;
    String topology = "linear";

    [[nodiscard]] static AggregateStripOutputConfig fromJsonObject(const JsonObjectConst& json)
    {
        AggregateStripOutputConfig config;
        config.key = json["key"] | "";
        config.enabled = json["enabled"] | true;
        config.topology = json["topology"] | "linear";

        JsonArrayConst members = json["members"].as<JsonArrayConst>();
        for (JsonVariantConst member : members)
        {
            config.members.emplace_back(member.as<const char*>());
        }

        return config;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["kind"] = Detail::outputKindToString(OutputKind::AggregateStrip);
        json["key"] = key.c_str();
        json["enabled"] = enabled;
        json["topology"] = topology.c_str();

        JsonArray jsonMembers = json["members"].to<JsonArray>();
        for (const String& member : members)
        {
            jsonMembers.add(member.c_str());
        }
    }
};

struct OutputConfig
{
    OutputKind kind = OutputKind::Strip;
    std::variant<StripOutputConfig, LightOutputConfig, AggregateStripOutputConfig> value = StripOutputConfig{};

    OutputConfig() = default;
    OutputConfig(OutputKind kindValue,
                 std::variant<StripOutputConfig, LightOutputConfig, AggregateStripOutputConfig> valueValue)
        : kind(kindValue), value(std::move(valueValue))
    {
    }

    [[nodiscard]] static OutputConfig fromJsonObject(const JsonObjectConst& json)
    {
        const OutputKind parsedKind = Detail::outputKindFromString(json["kind"] | "strip");

        switch (parsedKind)
        {
            case OutputKind::Light:
                return OutputConfig{parsedKind,
                                    std::variant<StripOutputConfig, LightOutputConfig, AggregateStripOutputConfig>(
                                        LightOutputConfig::fromJsonObject(json))};
            case OutputKind::AggregateStrip:
                return OutputConfig{parsedKind,
                                    std::variant<StripOutputConfig, LightOutputConfig, AggregateStripOutputConfig>(
                                        AggregateStripOutputConfig::fromJsonObject(json))};
            case OutputKind::Strip:
            default:
                return OutputConfig{parsedKind,
                                    std::variant<StripOutputConfig, LightOutputConfig, AggregateStripOutputConfig>(
                                        StripOutputConfig::fromJsonObject(json))};
        }
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();

        std::visit([&json](const auto& outputConfig) { outputConfig.writeJsonObject(json); }, value);

        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct HardwareConfig
{
    static constexpr const char* JsonSchema = "./hardware.schema.json";

    std::vector<OutputConfig> outputs;

    [[nodiscard]] static HardwareConfig fromJsonObject(const JsonObject& json)
    {
        HardwareConfig config;

        JsonArrayConst outputsJson = json["outputs"].as<JsonArrayConst>();
        for (JsonVariantConst outputValue : outputsJson)
        {
            config.outputs.emplace_back(OutputConfig::fromJsonObject(outputValue.as<JsonObjectConst>()));
        }

        return config;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["$schema"] = JsonSchema;

        JsonArray outputsJson = json["outputs"].to<JsonArray>();
        for (const OutputConfig& output : outputs)
        {
            JsonObject outputJson = outputsJson.add<JsonObject>();
            outputJson.set(output.toJsonObject());
        }

        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace PicoLED