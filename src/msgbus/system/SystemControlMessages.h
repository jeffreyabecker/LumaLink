#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "util/Json.h"

namespace PicoLED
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
        .schemaVersion = json["schemaVersion"] | 1,
        .stateVersion = json["stateVersion"] | 0,
        .previousStateVersion = readOptional<uint32_t>(json, "previousStateVersion"),
    };
}

struct SystemGlobalLightState
{
    std::string state;
};

[[nodiscard]] inline JsonValidationResult validateSystemGlobalLightState(const JsonObjectConst& json)
{
    if (!json["state"].is<const char*>())
    {
        return JsonValidationResult::failure("CTL_PAYLOAD_INVALID", "Global light state requires string field 'state'");
    }

    const std::string_view state = json["state"] | "";
    if (state != "on" && state != "off")
    {
        return JsonValidationResult::failure("CTL_PAYLOAD_INVALID", "Global light state must be 'on' or 'off'");
    }

    for (JsonPairConst entry : json)
    {
        if (std::string_view(entry.key().c_str()) != "state")
        {
            return JsonValidationResult::failure("CTL_PAYLOAD_INVALID",
                                                 "Global light state does not accept extra payload fields");
        }
    }

    return JsonValidationResult::success();
}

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

} // namespace PicoLED