#pragma once

#include <ArduinoJson.h>

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "util/Json.h"

namespace PicoLED
{

enum class OutputKind : uint8_t
{
    Strip,
    Light,
    AggregateStrip,
};

enum class OneWireCadence : uint8_t
{
    ThreeStep = 3,
    FourStep = 4,
};

struct OneWireTimingConfig
{
    uint32_t t0hNs = 400;
    uint32_t t0lNs = 850;
    uint32_t t1hNs = 800;
    uint32_t t1lNs = 450;
    uint32_t resetNs = 50000;
    OneWireCadence cadence = OneWireCadence::ThreeStep;
};

namespace Detail
{

static constexpr std::array<char, 5> LightChannels = {'R', 'G', 'B', 'W', 'C'};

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

[[nodiscard]] inline OutputKind outputKindFromString(const std::string_view kind)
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

} // namespace Detail

struct LightChannelPinMap
{
    std::optional<uint8_t> r;
    std::optional<uint8_t> g;
    std::optional<uint8_t> b;
    std::optional<uint8_t> w;
    std::optional<uint8_t> c;

    void set(const char channel, const uint8_t pin)
    {
        switch (channel)
        {
            case 'R':
                r = pin;
                return;
            case 'G':
                g = pin;
                return;
            case 'B':
                b = pin;
                return;
            case 'W':
                w = pin;
                return;
            case 'C':
                c = pin;
                return;
        }
    }

    [[nodiscard]] std::optional<uint8_t> get(const char channel) const
    {
        switch (channel)
        {
            case 'R':
                return r;
            case 'G':
                return g;
            case 'B':
                return b;
            case 'W':
                return w;
            case 'C':
                return c;
        }

        return std::nullopt;
    }

    [[nodiscard]] bool empty() const
    {
        return !r.has_value() && !g.has_value() && !b.has_value() && !w.has_value() && !c.has_value();
    }

    [[nodiscard]] std::size_t size() const
    {
        std::size_t count = 0;
        for (const std::optional<uint8_t>* pin : {&r, &g, &b, &w, &c})
        {
            if (pin->has_value())
            {
                ++count;
            }
        }

        return count;
    }
};

struct StripOutputConfig
{
    std::string key;
    bool enabled = true;
    std::string type = "Ws2812x";
    uint32_t length = 1;
    bool reversed = false;
    bool invertedOutput = false;
    bool invertGamma = false;
    std::string gammaMethod = "none";
    std::string autoWhiteLevel = "none";
    std::string colorOrder = "GRB";
    std::string protocolColorModel = "rgb";
    OneWireTimingConfig timing{};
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
        config.idleHigh = json["idleHigh"] | false;
        config.pioUnit = static_cast<uint8_t>(json["pioUnit"] | 0);
        config.timing = Detail::defaultOneWireTimingForType(config.type);

        JsonObjectConst timingJson = json["timing"].as<JsonObjectConst>();
        config.timing = Detail::oneWireTimingFromJsonObject(timingJson, config.timing);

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
        json["idleHigh"] = idleHigh;
        json["pioUnit"] = pioUnit;

        JsonObject timingJson = json["timing"].to<JsonObject>();
        Detail::writeOneWireTimingJson(timingJson, timing);

        writeOptional(json, "pin", pin);
        if (pins.has_value())
        {
            JsonArray jsonPins = json["pins"].to<JsonArray>();
            jsonPins.add((*pins)[0]);
            jsonPins.add((*pins)[1]);
        }
        writeOptional(json, "frequencyKHz", frequencyKHz);
    }
};

struct LightOutputConfig
{
    std::string key;
    bool enabled = true;
    std::string driver = "pwm";
    std::string providerId;
    LightChannelPinMap channelPins;
    bool pixelBacked = false;

    [[nodiscard]] static LightOutputConfig fromJsonObject(const JsonObjectConst& json)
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
            for (const char channel : Detail::LightChannels)
            {
                if (!channelPinsJson[Detail::lightChannelKey(channel)].isNull())
                {
                    config.channelPins.set(
                        channel,
                        static_cast<uint8_t>(channelPinsJson[Detail::lightChannelKey(channel)].as<uint32_t>()));
                }
            }
        }

        return config;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["kind"] = Detail::outputKindToString(OutputKind::Light);
        json["key"] = key.c_str();
        json["enabled"] = enabled;
        json["driver"] = driver.c_str();
        json["pixelBacked"] = pixelBacked;

        if (providerId.length() > 0)
        {
            json["providerId"] = providerId.c_str();
        }

        JsonObject jsonChannelPins = json["channelPins"].to<JsonObject>();
        for (const char channel : Detail::LightChannels)
        {
            const std::optional<uint8_t> pin = channelPins.get(channel);
            if (pin.has_value())
            {
                jsonChannelPins[Detail::lightChannelKey(channel)] = *pin;
            }
        }
    }
};

struct AggregateStripOutputConfig
{
    std::string key;
    bool enabled = true;
    std::vector<std::string> members;
    std::string topology = "linear";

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
        for (const std::string& member : members)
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