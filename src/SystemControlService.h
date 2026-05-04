#pragma once

#include <LumaLinkJson.h>

#include <array>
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

enum class SystemControlMutationOutcome
{
    Updated,
    Accepted,
    InvalidRequest,
    Conflict,
};

using SystemControlMutationOutcomeSpec = lumalink::json::spec::enum_string<
    SystemControlMutationOutcome,
    lumalink::json::spec::enum_values<
        lumalink::json::spec::enum_value<SystemControlMutationOutcome::Updated, "updated",
                                         lumalink::json::schema_meta::title<"Updated">>,
        lumalink::json::spec::enum_value<SystemControlMutationOutcome::Accepted, "accepted",
                                         lumalink::json::schema_meta::title<"Accepted">>,
        lumalink::json::spec::enum_value<SystemControlMutationOutcome::InvalidRequest, "invalid_request",
                                         lumalink::json::schema_meta::title<"Invalid Request">>,
        lumalink::json::spec::enum_value<SystemControlMutationOutcome::Conflict, "conflict",
                                         lumalink::json::schema_meta::title<"Conflict">>>>;

struct SystemControlMutationResult
{
    SystemControlMutationOutcome outcome = SystemControlMutationOutcome::Conflict;
};

using SystemControlMutationResultSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"outcome", SystemControlMutationOutcomeSpec>>;

class SystemControlService
{
  public:
        SystemControlService(RenderingManager& renderingManager, IRuntime& runtime);
    SystemStatus getSystemStatus() const;
    SystemControlMutationResult setGlobalLightPower(bool enabled) const;
    SystemControlMutationResult setGlobalBrightness(uint32_t brightness) const;
    SystemControlMutationResult requestShutdown() const;
    SystemControlMutationResult requestReboot() const;

  private:
    RenderingManager& renderingManager_;
    IRuntime& runtime_;
};

} // namespace lumalink