#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string_view>

#include "util/Json.h"

namespace PicoLED
{

struct ApplySystemStateCommand
{
    static constexpr std::string_view TypeKey = "command.system.state.apply";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","properties":{"powerEnabled":{"type":"boolean"},"brightness":{"type":"integer","minimum":0,"maximum":255}},"additionalProperties":false})json";

    std::optional<bool> powerEnabled;
    std::optional<uint16_t> brightness;

    [[nodiscard]] static ApplySystemStateCommand fromJsonObject(const JsonObjectConst& json)
    {
        ApplySystemStateCommand command;

        if (!json["powerEnabled"].isNull())
        {
            command.powerEnabled = json["powerEnabled"].as<bool>();
        }

        if (!json["brightness"].isNull())
        {
            command.brightness = json["brightness"].as<uint16_t>();
        }

        return command;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        writeOptional(json, "powerEnabled", powerEnabled);
        writeOptional(json, "brightness", brightness);
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct GetSystemStateQuery
{
    static constexpr std::string_view TypeKey = "query.system.state";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static GetSystemStateQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetSystemStateQuery{};
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        return jsonDocument_.to<JsonObject>();
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct SystemStateReadModel
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","generatedAtMs","powerEnabled","brightness","renderAppliedStateVersion"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"generatedAtMs":{"type":"integer"},"powerEnabled":{"type":"boolean"},"brightness":{"type":"integer","minimum":0,"maximum":255},"renderAppliedStateVersion":{"type":"integer"}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t generatedAtMs = 0;
    bool powerEnabled = true;
    uint8_t brightness = 255;
    uint32_t renderAppliedStateVersion = 0;

    [[nodiscard]] static SystemStateReadModel fromJsonObject(const JsonObjectConst& json)
    {
        SystemStateReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.generatedAtMs = json["generatedAtMs"] | 0;
        model.powerEnabled = json["powerEnabled"] | true;
        model.brightness = static_cast<uint8_t>(std::min<uint32_t>(json["brightness"] | 255, 255));
        model.renderAppliedStateVersion = json["renderAppliedStateVersion"] | 0;
        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        json["generatedAtMs"] = generatedAtMs;
        json["powerEnabled"] = powerEnabled;
        json["brightness"] = brightness;
        json["renderAppliedStateVersion"] = renderAppliedStateVersion;
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace PicoLED