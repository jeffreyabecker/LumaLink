#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include "PicoLedConfig.h"

namespace PicoLED
{

struct DeviceConfig
{
    String name = "picoled";
    String version = ProjectVersion;

    [[nodiscard]] static DeviceConfig fromJsonObject(const JsonObject& json)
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