#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "util/Json.h"

namespace PicoLED::MsgBus::System
{

struct SystemMutationResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::optional<uint32_t> previousStateVersion = std::nullopt;
};

inline constexpr std::string_view SystemMutationResponseJsonSchema =
    R"json({"type":"object","required":["schemaVersion","stateVersion"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"previousStateVersion":{"type":"integer"}}})json";

inline constexpr std::string_view SystemGlobalLightStateJsonSchema =
    R"json({"type":"object","required":["state"],"properties":{"state":{"type":"string","enum":["on","off"]}},"additionalProperties":false})json";

[[nodiscard]] inline JsonDocument serializeSystemMutationResponse(const SystemMutationResponse& response)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = response.schemaVersion;
    json["stateVersion"] = response.stateVersion;
    writeOptional(json, "previousStateVersion", response.previousStateVersion);
    return document;
}

[[nodiscard]] inline SystemMutationResponse parseSystemMutationResponse(const JsonObjectConst& json)
{
    return SystemMutationResponse{
        .schemaVersion = json["schemaVersion"] | static_cast<uint32_t>(1u),
        .stateVersion = json["stateVersion"] | static_cast<uint32_t>(0u),
        .previousStateVersion = json["previousStateVersion"].isNull()
                                    ? std::nullopt
                                    : std::optional<uint32_t>(json["previousStateVersion"] | static_cast<uint32_t>(0u)),
    };
}

struct SystemGlobalLightState
{
    std::string state;
};

[[nodiscard]] inline SystemGlobalLightState parseSystemGlobalLightState(const JsonObjectConst& json)
{
    return SystemGlobalLightState{.state = json["state"] | "off"};
}

[[nodiscard]] inline JsonDocument serializeSystemGlobalLightState(const SystemGlobalLightState& state)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["state"] = state.state.c_str();
    return document;
}

struct PostSystemRebootMessage
{
    static constexpr std::string_view MessageId = "post /system/reboot";

    using Result = SystemMutationResponse;
};

struct PostSystemGlobalLightStateMessage
{
    static constexpr std::string_view MessageId = "post /system/global-light-state";
    static constexpr std::string_view JsonSchema = SystemGlobalLightStateJsonSchema;

    using Result = SystemGlobalLightState;
};

} // namespace PicoLED::MsgBus::System