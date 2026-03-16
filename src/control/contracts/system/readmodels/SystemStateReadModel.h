#pragma once

#include <cstdint>

#include "util/Json.h"

namespace PicoLED
{

struct SystemStateReadModel
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","generatedAtMs","powerEnabled"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"generatedAtMs":{"type":"integer"},"powerEnabled":{"type":"boolean"}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t generatedAtMs = 0;
    bool powerEnabled = true;

    [[nodiscard]] static SystemStateReadModel fromJsonObject(const JsonObjectConst& json)
    {
        SystemStateReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.generatedAtMs = json["generatedAtMs"] | 0;
        model.powerEnabled = json["powerEnabled"] | true;
        return model;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        json["generatedAtMs"] = generatedAtMs;
        json["powerEnabled"] = powerEnabled;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        writeJsonObject(json);
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace PicoLED