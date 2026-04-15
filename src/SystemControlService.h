#pragma once

#include <LumaLinkJson.h>

#include <array>
#include "HardwareManager.h"
#include "RenderingManager.h"
#include "IRuntime.h"
#include "IdSpec.h"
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

struct HardwareSnapshot
{
    std::vector<HardwareResourcePool> resourcePools;
    std::vector<HardwareAllocation> allocations;

     bool operator==(const HardwareSnapshot& other) const = default;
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

struct SystemControlMutationOutcomeCodec : json::enum_codec<SystemControlMutationOutcomeCodec, SystemControlMutationOutcome>
{
    static constexpr std::array<json::traits::enum_mapping_entry<SystemControlMutationOutcome>, 4> values{{
        {"updated",         SystemControlMutationOutcome::Updated},
        {"accepted",        SystemControlMutationOutcome::Accepted},
        {"invalid_request", SystemControlMutationOutcome::InvalidRequest},
        {"conflict",        SystemControlMutationOutcome::Conflict},
    }};
};

using SystemControlMutationOutcomeSpec = json::spec::enum_string<SystemControlMutationOutcomeCodec>;

struct SystemControlMutationResult
{
    SystemControlMutationOutcome outcome = SystemControlMutationOutcome::Conflict;
};

using SystemControlMutationResultSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"outcome", SystemControlMutationOutcomeSpec>>;

class SystemControlService
{
  public:
    SystemControlService(RenderingManager& renderingManager, const HardwareManager& hardwareManager,
                                                 IRuntime* runtime);
     SystemStatus getSystemStatus() const;
     std::span<const HardwareResourcePool> resourcePools() const;
     std::span<const HardwareAllocation> allocations() const;
     uint16_t allocatedCount(const HardwareResourceType& resourceType) const;
     uint16_t availableCount(const HardwareResourceType& resourceType) const;
     SystemControlMutationResult setGlobalLightPower(bool enabled) const;
     SystemControlMutationResult setGlobalBrightness(uint32_t brightness) const;
     SystemControlMutationResult requestShutdown() const;
     SystemControlMutationResult requestReboot() const;

  private:
    RenderingManager& renderingManager_;
    const HardwareManager& hardwareManager_;
        IRuntime* runtime_ = nullptr;
};

} // namespace lumalink