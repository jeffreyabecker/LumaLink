#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ColorTypes.h"
#include "kernel/HardwareManager.h"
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

inline constexpr std::string_view SystemGlobalLightSnapshotJsonSchema =
    R"json({"type":"object","required":["schemaVersion","stateVersion","power","brightness","brightnessRange"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"power":{"type":"string","enum":["on","off"]},"brightness":{"type":"integer"},"brightnessRange":{"type":"object","required":["min","max"],"properties":{"min":{"type":"integer"},"max":{"type":"integer"}},"additionalProperties":false},"transitionMs":{"type":"integer"}},"additionalProperties":false})json";

inline constexpr std::string_view SystemGlobalBrightnessMutationJsonSchema =
    R"json({"type":"object","required":["brightness"],"properties":{"brightness":{"type":"integer"}},"additionalProperties":false})json";

inline constexpr std::string_view SystemRuntimeStatusJsonSchema =
    R"json({"type":"object","required":["schemaVersion","stateVersion","lifecycleState","ready","degraded","millisecondsPerTick","degradedReasons"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"lifecycleState":{"type":"string"},"ready":{"type":"boolean"},"degraded":{"type":"boolean"},"millisecondsPerTick":{"type":"integer","description":"Render tick period in milliseconds; clients may surface this as the ms_per_tick device constant."},"degradedReasons":{"type":"array","items":{"type":"string"}}}})json";

inline constexpr std::string_view SystemHardwareSnapshotJsonSchema =
    R"json({"type":"object","required":["schemaVersion","stateVersion","resourcePools","allocations"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"resourcePools":{"type":"array","items":{"type":"object","required":["resourceType","totalCount","allocatedCount","availableCount","individuallyAddressable"],"properties":{"resourceType":{"type":"string"},"totalCount":{"type":"integer"},"allocatedCount":{"type":"integer"},"availableCount":{"type":"integer"},"individuallyAddressable":{"type":"boolean"}}}},"allocations":{"type":"array","items":{"type":"object","required":["resourceType","index","owner","ownerKey","purpose"],"properties":{"resourceType":{"type":"string"},"index":{"type":"integer"},"owner":{"type":"string"},"ownerKey":{"type":"string"},"purpose":{"type":"string"}}}}}})json";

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

struct SystemGlobalLightSnapshot
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::string power = "on";
    uint32_t brightness = Color::MaxComponent;
    uint32_t brightnessMin = 0;
    uint32_t brightnessMax = Color::MaxComponent;
    std::optional<uint32_t> transitionMs = std::nullopt;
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

struct SystemHardwareResourcePoolSnapshot
{
    std::string resourceType;
    uint32_t totalCount = 0;
    uint32_t allocatedCount = 0;
    uint32_t availableCount = 0;
    bool individuallyAddressable = false;
};

struct SystemHardwareAllocationSnapshot
{
    std::string resourceType;
    uint32_t index = 0;
    std::string owner;
    std::string ownerKey;
    std::string purpose;
};

struct SystemHardwareSnapshot
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 1;
    std::vector<SystemHardwareResourcePoolSnapshot> resourcePools{};
    std::vector<SystemHardwareAllocationSnapshot> allocations{};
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

[[nodiscard]] inline JsonDocument serializeSystemGlobalLightSnapshot(const SystemGlobalLightSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["stateVersion"] = snapshot.stateVersion;
    json["power"] = snapshot.power.c_str();
    json["brightness"] = snapshot.brightness;

    JsonObject brightnessRange = json["brightnessRange"].to<JsonObject>();
    brightnessRange["min"] = snapshot.brightnessMin;
    brightnessRange["max"] = snapshot.brightnessMax;
    writeOptional(json, "transitionMs", snapshot.transitionMs);
    return document;
}

[[nodiscard]] inline SystemGlobalLightSnapshot parseSystemGlobalLightSnapshot(const JsonObjectConst& json)
{
    const JsonObjectConst brightnessRange = json["brightnessRange"].as<JsonObjectConst>();

    return SystemGlobalLightSnapshot{
        .schemaVersion = json["schemaVersion"] | static_cast<uint32_t>(1u),
        .stateVersion = json["stateVersion"] | static_cast<uint32_t>(0u),
        .power = json["power"] | "on",
        .brightness = json["brightness"] | static_cast<uint32_t>(Color::MaxComponent),
        .brightnessMin = brightnessRange["min"] | static_cast<uint32_t>(0u),
        .brightnessMax = brightnessRange["max"] | static_cast<uint32_t>(Color::MaxComponent),
        .transitionMs = json["transitionMs"].isNull()
                            ? std::nullopt
                            : std::optional<uint32_t>(json["transitionMs"] | static_cast<uint32_t>(0u)),
    };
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

[[nodiscard]] inline JsonDocument serializeSystemHardwareSnapshot(const SystemHardwareSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["stateVersion"] = snapshot.stateVersion;

    JsonArray resourcePoolsJson = json["resourcePools"].to<JsonArray>();
    for (const SystemHardwareResourcePoolSnapshot& resourcePool : snapshot.resourcePools)
    {
        JsonObject poolJson = resourcePoolsJson.add<JsonObject>();
        poolJson["resourceType"] = resourcePool.resourceType;
        poolJson["totalCount"] = resourcePool.totalCount;
        poolJson["allocatedCount"] = resourcePool.allocatedCount;
        poolJson["availableCount"] = resourcePool.availableCount;
        poolJson["individuallyAddressable"] = resourcePool.individuallyAddressable;
    }

    JsonArray allocationsJson = json["allocations"].to<JsonArray>();
    for (const SystemHardwareAllocationSnapshot& allocation : snapshot.allocations)
    {
        JsonObject allocationJson = allocationsJson.add<JsonObject>();
        allocationJson["resourceType"] = allocation.resourceType;
        allocationJson["index"] = allocation.index;
        allocationJson["owner"] = allocation.owner;
        allocationJson["ownerKey"] = allocation.ownerKey;
        allocationJson["purpose"] = allocation.purpose;
    }

    return document;
}

[[nodiscard]] inline SystemHardwareSnapshot parseSystemHardwareSnapshot(const JsonObjectConst& json)
{
    SystemHardwareSnapshot snapshot{
        .schemaVersion = json["schemaVersion"] | static_cast<uint32_t>(1u),
        .stateVersion = json["stateVersion"] | static_cast<uint32_t>(1u),
    };

    for (JsonVariantConst resourcePoolValue : json["resourcePools"].as<JsonArrayConst>())
    {
        const JsonObjectConst poolJson = resourcePoolValue.as<JsonObjectConst>();
        snapshot.resourcePools.push_back(SystemHardwareResourcePoolSnapshot{
            .resourceType = poolJson["resourceType"] | "",
            .totalCount = poolJson["totalCount"] | static_cast<uint32_t>(0u),
            .allocatedCount = poolJson["allocatedCount"] | static_cast<uint32_t>(0u),
            .availableCount = poolJson["availableCount"] | static_cast<uint32_t>(0u),
            .individuallyAddressable = poolJson["individuallyAddressable"] | false,
        });
    }

    for (JsonVariantConst allocationValue : json["allocations"].as<JsonArrayConst>())
    {
        const JsonObjectConst allocationJson = allocationValue.as<JsonObjectConst>();
        snapshot.allocations.push_back(SystemHardwareAllocationSnapshot{
            .resourceType = allocationJson["resourceType"] | "",
            .index = allocationJson["index"] | static_cast<uint32_t>(0u),
            .owner = allocationJson["owner"] | "",
            .ownerKey = allocationJson["ownerKey"] | "",
            .purpose = allocationJson["purpose"] | "",
        });
    }

    return snapshot;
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

struct GetSystemGlobalLightMessage
{
    static constexpr std::string_view MessageId = "system.global-light.get";

    using Result = SystemGlobalLightSnapshot;
};

struct PostSystemGlobalBrightnessMessage
{
    static constexpr std::string_view MessageId = "system.global-brightness.set";
    static constexpr std::string_view JsonSchema = SystemGlobalBrightnessMutationJsonSchema;

    using Result = SystemGlobalLightSnapshot;

    Color::ComponentType brightness = Color::MaxComponent;
};

struct GetSystemHardwareSnapshotMessage
{
    static constexpr std::string_view MessageId = "system.hardware.get";

    using Result = SystemHardwareSnapshot;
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