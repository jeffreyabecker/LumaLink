#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "colors/Color.h"
#include "kernel/HardwareManager.h"
#include "platform/IRuntimeControlSurface.h"

template <> struct lumalink::json::traits::enum_strings<lumalink::HardwareResourceType>
{
    static constexpr std::array<lumalink::json::traits::enum_mapping_entry<lumalink::HardwareResourceType>, 8> values{{
        {"gpioPin", lumalink::HardwareResourceType::GpioPin},
        {"pioUnit", lumalink::HardwareResourceType::PioUnit},
        {"pioStateMachine", lumalink::HardwareResourceType::PioStateMachine},
        {"dmaChannel", lumalink::HardwareResourceType::DmaChannel},
        {"spiBus", lumalink::HardwareResourceType::SpiBus},
        {"i2cBus", lumalink::HardwareResourceType::I2cBus},
        {"uart", lumalink::HardwareResourceType::Uart},
        {"pwmSlice", lumalink::HardwareResourceType::PwmSlice},
    }};
};

template <> struct lumalink::json::traits::enum_strings<lumalink::HardwareOwner>
{
    static constexpr std::array<lumalink::json::traits::enum_mapping_entry<lumalink::HardwareOwner>, 13> values{{
        {"configurationManager", lumalink::HardwareOwner::ConfigurationManager},
        {"hardwareManager", lumalink::HardwareOwner::HardwareManager},
        {"app", lumalink::HardwareOwner::App},
        {"paletteCatalogStore", lumalink::HardwareOwner::PaletteCatalogStore},
        {"renderingManager", lumalink::HardwareOwner::RenderingManager},
        {"renderPipeline", lumalink::HardwareOwner::RenderPipeline},
        {"serialAdapter", lumalink::HardwareOwner::SerialAdapter},
        {"httpAdapter", lumalink::HardwareOwner::HttpAdapter},
        {"ddpAdapter", lumalink::HardwareOwner::DdpAdapter},
        {"cyw43WifiStack", lumalink::HardwareOwner::Cyw43WifiStack},
        {"moduleInstance", lumalink::HardwareOwner::ModuleInstance},
        {"outputInstance", lumalink::HardwareOwner::OutputInstance},
        {"systemComponent", lumalink::HardwareOwner::SystemComponent},
    }};
};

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
    HardwareResourceType resourceType = HardwareResourceType::GpioPin;
    uint32_t totalCount = 0;
    uint32_t allocatedCount = 0;
    uint32_t availableCount = 0;
    bool individuallyAddressable = false;

    [[nodiscard]] bool operator==(const HardwareResourcePoolView& other) const = default;
};

struct HardwareAllocationView
{
    HardwareResourceType resourceType = HardwareResourceType::GpioPin;
    uint32_t index = 0;
    HardwareOwner owner = HardwareOwner::SystemComponent;
    std::string ownerKey;
    std::string purpose;

    [[nodiscard]] bool operator==(const HardwareAllocationView& other) const = default;
};

struct RuntimeStatusView
{
    std::string lifecycleState;
    bool ready = false;
    bool degraded = false;
    uint32_t millisecondsPerTick = render::RenderTickPeriodMs;
    std::vector<std::string> degradedReasons{};

    [[nodiscard]] bool operator==(const RuntimeStatusView& other) const = default;
};

struct HardwareSnapshot
{
    std::vector<HardwareResourcePoolView> resourcePools;
    std::vector<HardwareAllocationView> allocations;

    [[nodiscard]] bool operator==(const HardwareSnapshot& other) const = default;
};

using RuntimeStatusResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"lifecycleState", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"ready", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"degraded", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"millisecondsPerTick", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"degradedReasons", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

using BrightnessRangeSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"min", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"max", lumalink::json::spec::integer<>>>;

using GlobalLightSnapshotSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"power", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"brightness", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"brightnessRange", BrightnessRangeSpec>>;

using GlobalLightPowerRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"state", lumalink::json::spec::string<>>>;

using GlobalBrightnessRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"brightness", lumalink::json::spec::integer<>>>;

using HardwareResourcePoolSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"resourceType", lumalink::json::spec::enum_string<HardwareResourceType>>,
    lumalink::json::spec::field<"totalCount", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"allocatedCount", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"availableCount", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"individuallyAddressable", lumalink::json::spec::boolean<>>>;

using HardwareAllocationSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"resourceType", lumalink::json::spec::enum_string<HardwareResourceType>>,
    lumalink::json::spec::field<"index", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"owner", lumalink::json::spec::enum_string<HardwareOwner>>,
    lumalink::json::spec::field<"ownerKey", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"purpose", lumalink::json::spec::string<>>>;

using HardwareSnapshotSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"resourcePools", lumalink::json::spec::array_of<HardwareResourcePoolSpec>>,
    lumalink::json::spec::field<"allocations", lumalink::json::spec::array_of<HardwareAllocationSpec>>>;

} // namespace lumalink::http_system_json