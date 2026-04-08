#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <json.h>

#include "ColorTypes.h"
#include "platform/IRuntimeControlSurface.h"

namespace lumalink::http_system_json
{

struct BrightnessRange
{
    uint32_t min = 0;
    uint32_t max = lw::Color::MaxComponent;

    [[nodiscard]] bool operator==(const BrightnessRange& other) const = default;
};

struct GlobalLightSnapshot
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::string power;
    uint32_t brightness = 0;
    BrightnessRange brightnessRange;

    [[nodiscard]] bool operator==(const GlobalLightSnapshot& other) const = default;
};

struct GlobalLightPowerRequest
{
    std::string state;

    [[nodiscard]] bool operator==(const GlobalLightPowerRequest& other) const = default;
};

struct GlobalBrightnessRequest
{
    uint32_t brightness = 0;

    [[nodiscard]] bool operator==(const GlobalBrightnessRequest& other) const = default;
};

struct HardwareResourcePoolView
{
    std::string resourceType;
    uint32_t totalCount = 0;
    uint32_t allocatedCount = 0;
    uint32_t availableCount = 0;
    bool individuallyAddressable = false;

    [[nodiscard]] bool operator==(const HardwareResourcePoolView& other) const = default;
};

struct HardwareAllocationView
{
    std::string resourceType;
    uint32_t index = 0;
    std::string owner;
    std::string ownerKey;
    std::string purpose;

    [[nodiscard]] bool operator==(const HardwareAllocationView& other) const = default;
};

struct HardwareSnapshotResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<HardwareResourcePoolView> resourcePools;
    std::vector<HardwareAllocationView> allocations;

    [[nodiscard]] bool operator==(const HardwareSnapshotResponse& other) const = default;
};

using RuntimeStatusResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"lifecycleState", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"ready", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"degraded", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"millisecondsPerTick", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"degradedReasons", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

using BrightnessRangeSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"min", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"max", lumalink::json::spec::integer<>>>;

using GlobalLightSnapshotSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"power", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"brightness", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"brightnessRange", BrightnessRangeSpec>>;

using GlobalLightPowerRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"state", lumalink::json::spec::string<>>>;

using GlobalBrightnessRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"brightness", lumalink::json::spec::integer<>>>;

using HardwareResourcePoolSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"resourceType", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"totalCount", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"allocatedCount", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"availableCount", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"individuallyAddressable", lumalink::json::spec::boolean<>>>;

using HardwareAllocationSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"resourceType", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"index", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"owner", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"ownerKey", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"purpose", lumalink::json::spec::string<>>>;

using HardwareSnapshotResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"resourcePools", lumalink::json::spec::array_of<HardwareResourcePoolSpec>>,
    lumalink::json::spec::field<"allocations", lumalink::json::spec::array_of<HardwareAllocationSpec>>>;

} // namespace lumalink::http_system_json