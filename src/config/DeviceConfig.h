#pragma once

#include <ArduinoJson.h>

#include <string>

#include "PicoLedConfig.h"

namespace PicoLED
{

struct DeviceConfig
{
    std::string name = "picoled";
    std::string version = ProjectVersion;

    [[nodiscard]] static DeviceConfig fromJsonObject(const JsonObjectConst& json)
    {
        DeviceConfig config;
        config.name = json["name"] | "picoled";
        config.version = json["version"] | ProjectVersion;
        return config;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["name"] = name.c_str();
        json["version"] = version.c_str();
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace PicoLED