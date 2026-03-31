#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "render/RenderTiming.h"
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

inline constexpr std::string_view SystemRuntimeStatusJsonSchema =
    R"json({"type":"object","required":["schemaVersion","stateVersion","lifecycleState","ready","degraded","millisecondsPerTick","degradedReasons"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"lifecycleState":{"type":"string"},"ready":{"type":"boolean"},"degraded":{"type":"boolean"},"millisecondsPerTick":{"type":"integer","description":"Render tick period in milliseconds; clients may surface this as the ms_per_tick device constant."},"degradedReasons":{"type":"array","items":{"type":"string"}}}})json";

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

struct SystemRuntimeStatus
{
    uint32_t schemaVersion = 2;
    uint32_t stateVersion = 0;
    std::string lifecycleState;
    bool ready = false;
    bool degraded = false;
    uint32_t millisecondsPerTick = Render::RenderTickPeriodMs;
    std::vector<std::string> degradedReasons{};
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

[[nodiscard]] inline JsonDocument serializeSystemRuntimeStatus(const SystemRuntimeStatus& status)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = status.schemaVersion;
    json["stateVersion"] = status.stateVersion;
    json["lifecycleState"] = status.lifecycleState.c_str();
    json["ready"] = status.ready;
    json["degraded"] = status.degraded;
    json["millisecondsPerTick"] = status.millisecondsPerTick;

    JsonArray reasons = json["degradedReasons"].to<JsonArray>();
    for (const std::string& reason : status.degradedReasons)
    {
        reasons.add(reason.c_str());
    }

    return document;
}

[[nodiscard]] inline SystemRuntimeStatus parseSystemRuntimeStatus(const JsonObjectConst& json)
{
    SystemRuntimeStatus status;
    status.schemaVersion = json["schemaVersion"] | static_cast<uint32_t>(1u);
    status.stateVersion = json["stateVersion"] | static_cast<uint32_t>(0u);
    status.lifecycleState = json["lifecycleState"] | "Constructed";
    status.ready = json["ready"] | false;
    status.degraded = json["degraded"] | false;
    status.millisecondsPerTick = json["millisecondsPerTick"] | Render::RenderTickPeriodMs;

    const JsonArrayConst degradedReasons = json["degradedReasons"].as<JsonArrayConst>();
    for (JsonVariantConst value : degradedReasons)
    {
        if (value.is<const char*>())
        {
            status.degradedReasons.emplace_back(value.as<const char*>());
        }
    }

    return status;
}

struct PostSystemRebootMessage
{
    static constexpr std::string_view MessageId = "system.reboot";

    using Result = SystemMutationResponse;
};

struct PostSystemGlobalLightStateMessage
{
    static constexpr std::string_view MessageId = "system.global-light-state.set";
    static constexpr std::string_view JsonSchema = SystemGlobalLightStateJsonSchema;

    using Result = SystemGlobalLightState;

    std::string state;
};

struct GetSystemRuntimeStatusMessage
{
    static constexpr std::string_view MessageId = "system.runtime.status.get";

    using Result = SystemRuntimeStatus;
};

struct PostSystemRuntimeShutdownMessage
{
    static constexpr std::string_view MessageId = "system.runtime.shutdown";

    using Result = SystemMutationResponse;
};

} // namespace PicoLED::MsgBus::System