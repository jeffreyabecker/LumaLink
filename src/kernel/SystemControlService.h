#pragma once

#include <LumaLinkJson.h>

#include <array>
#include <optional>

#include "kernel/HardwareManager.h"
#include "kernel/RenderingManager.h"
#include "platform/IRuntimeControlSurface.h"

namespace lumalink
{

struct SystemStatus
{
    bool power = true;
    lw::Color::ComponentType brightness = lw::Color::MaxComponent;
    lw::Color::ComponentType maxBrightness = lw::Color::MaxComponent;

    std::string lifecycleState;
    bool ready = false;
    bool degraded = false;
    uint32_t millisecondsPerTick = render::RenderTickPeriodMs;
    std::vector<std::string> degradedReasons{};
};

using SystemStatusSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"power", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"brightness", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"maxBrightness", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"lifecycleState", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"ready", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"degraded", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"millisecondsPerTick", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"degradedReasons", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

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

struct HardwareSnapshot
{
    std::vector<HardwareResourcePool> resourcePools;
    std::vector<HardwareAllocation> allocations;

    [[nodiscard]] bool operator==(const HardwareSnapshot& other) const = default;
};

using HardwareSnapshotSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"resourcePools", lumalink::json::spec::array_of<HardwareResourcePoolSpec>>,
    lumalink::json::spec::field<"allocations", lumalink::json::spec::array_of<HardwareAllocationSpec>>>;

enum class SystemControlMutationOutcome
{
    Updated,
    Accepted,
    InvalidRequest,
    Conflict,
};

namespace json::traits
{

template <> struct enum_strings<SystemControlMutationOutcome>
{
    static constexpr std::array<enum_mapping_entry<SystemControlMutationOutcome>, 4> values{{
        {"updated", SystemControlMutationOutcome::Updated},
        {"accepted", SystemControlMutationOutcome::Accepted},
        {"invalid_request", SystemControlMutationOutcome::InvalidRequest},
        {"conflict", SystemControlMutationOutcome::Conflict},
    }};
};

} // namespace json::traits

using SystemControlMutationOutcomeSpec = lumalink::json::spec::enum_string<SystemControlMutationOutcome>;

struct SystemControlMutationResult
{
    SystemControlMutationOutcome outcome = SystemControlMutationOutcome::Conflict;
    uint32_t stateVersion = 0;
    std::optional<uint32_t> previousStateVersion = std::nullopt;
};

using SystemControlMutationResultSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"outcome", SystemControlMutationOutcomeSpec>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"previousStateVersion",
                                lumalink::json::spec::optional<lumalink::json::spec::integer<>>>>;

class SystemControlService
{
  public:
    SystemControlService(RenderingManager& renderingManager, const HardwareManager& hardwareManager,
                         IRuntimeControlSurface* runtimeControl);
    [[nodiscard]] SystemStatus getSystemStatus() const;
    [[nodiscard]] std::span<const HardwareResourcePool> resourcePools() const;
    [[nodiscard]] std::span<const HardwareAllocation> allocations() const;
    [[nodiscard]] uint16_t allocatedCount(const HardwareResourceType& resourceType) const;
    [[nodiscard]] uint16_t availableCount(const HardwareResourceType& resourceType) const;
    [[nodiscard]] SystemControlMutationResult setGlobalLightPower(bool enabled) const;
    [[nodiscard]] SystemControlMutationResult setGlobalBrightness(uint32_t brightness) const;
    [[nodiscard]] SystemControlMutationResult requestShutdown() const;
    [[nodiscard]] SystemControlMutationResult requestReboot() const;

  private:
    RenderingManager& renderingManager_;
    const HardwareManager& hardwareManager_;
    IRuntimeControlSurface* runtimeControl_ = nullptr;
};

} // namespace lumalink