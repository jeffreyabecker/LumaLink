#pragma once

#include <string>
#include <string_view>

#include "util/Json.h"

namespace PicoLED
{

namespace SerialControl
{

struct SerialControlStatusReadModel
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","healthy","adapterId","boundInterface","moduleStatus"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"healthy":{"type":"boolean"},"adapterId":{"type":"string"},"boundInterface":{"type":"string"},"moduleStatus":{"type":"string"}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 1;
    bool healthy = true;
    std::string adapterId = "serial";
    std::string boundInterface = "Serial";
    std::string moduleStatus = "healthy";

    [[nodiscard]] static SerialControlStatusReadModel fromJsonObject(const JsonObjectConst& json)
    {
        SerialControlStatusReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 1;
        model.healthy = json["healthy"] | true;
        model.adapterId = json["adapterId"] | "serial";
        model.boundInterface = json["boundInterface"] | "Serial";
        model.moduleStatus = json["moduleStatus"] | "healthy";
        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        json["healthy"] = healthy;
        json["adapterId"] = adapterId.c_str();
        json["boundInterface"] = boundInterface.c_str();
        json["moduleStatus"] = moduleStatus.c_str();
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct GetSerialControlStatusQuery
{
    static constexpr std::string_view TypeKey = "query.serial.control.status";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static GetSerialControlStatusQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetSerialControlStatusQuery{};
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        return jsonDocument_.to<JsonObject>();
    }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace SerialControl

} // namespace PicoLED