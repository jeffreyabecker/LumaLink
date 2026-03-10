#pragma once

#include <ArduinoJson.h>

#include <array>
#include <optional>
#include <string>
#include <string_view>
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

[[nodiscard]] inline std::size_t lightChannelIndex(const char channel)
{
    switch (channel)
    {
        case 'R':
            return 0;
        case 'G':
            return 1;
        case 'B':
            return 2;
        case 'W':
            return 3;
        case 'C':
            return 4;
    }

    return 0;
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

[[nodiscard]] inline std::size_t legacyLightChannelOrder(const std::string_view type, std::array<char, 5>& channels)
{
    if (type == "switch" || type == "dimmer")
    {
        channels[0] = 'W';
        return 1;
    }

    if (type == "cct")
    {
        channels[0] = 'W';
        channels[1] = 'C';
        return 2;
    }

    if (type == "rgb")
    {
        channels[0] = 'R';
        channels[1] = 'G';
        channels[2] = 'B';
        return 3;
    }

    if (type == "rgbw")
    {
        channels[0] = 'R';
        channels[1] = 'G';
        channels[2] = 'B';
        channels[3] = 'W';
        return 4;
    }

    return 0;
}

template <typename TValue> void writeOptional(JsonObject& json, const char* key, const std::optional<TValue>& value)
{
    if (value.has_value())
    {
        json[key] = *value;
    }
}

} // namespace Detail

struct LightChannelPinMap
{
    std::array<std::optional<uint8_t>, Detail::LightChannels.size()> values{};

    void set(const char channel, const uint8_t pin) { values[Detail::lightChannelIndex(channel)] = pin; }

    [[nodiscard]] std::optional<uint8_t> get(const char channel) const
    {
        return values[Detail::lightChannelIndex(channel)];
    }

    [[nodiscard]] bool empty() const
    {
        for (const std::optional<uint8_t>& pin : values)
        {
            if (pin.has_value())
            {
                return false;
            }
        }

        return true;
    }

    [[nodiscard]] std::size_t size() const
    {
        std::size_t count = 0;
        for (const std::optional<uint8_t>& pin : values)
        {
            if (pin.has_value())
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
    std::string timingProfile = "generic800";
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
        else
        {
            std::array<char, 5> legacyChannels{};
            const std::size_t legacyChannelCount =
                Detail::legacyLightChannelOrder(json["lightType"] | "", legacyChannels);

            if (!json["pin"].isNull() && legacyChannelCount > 0)
            {
                config.channelPins.set(legacyChannels[0], static_cast<uint8_t>(json["pin"].as<uint32_t>()));
            }

            JsonArrayConst pinArray = json["pins"].as<JsonArrayConst>();
            if (!pinArray.isNull())
            {
                for (std::size_t index = 0; index < pinArray.size() && index < legacyChannelCount; ++index)
                {
                    config.channelPins.set(legacyChannels[index], static_cast<uint8_t>(pinArray[index].as<uint32_t>()));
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