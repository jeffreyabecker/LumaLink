#include "SystemControlService.h"

namespace lumalink
{

namespace
{

SystemControlMutationResult mutationResult(SystemControlMutationOutcome outcome)
{
    return SystemControlMutationResult{outcome};
}

} // namespace

SystemControlService::SystemControlService(RenderingManager& renderingManager, IRuntime& runtime)
    : renderingManager_(renderingManager), runtime_(runtime)
{
}

SystemStatus SystemControlService::getSystemStatus() const
{
    auto runtimeStatus = runtime_.getRuntimeControlSnapshot();
    SystemStatus status{};
    status.power = renderingManager_.globalLightEnabled();
    status.brightness = renderingManager_.globalBrightness();
    status.maxBrightness = lw::Color::MaxComponent;
    status.lifecycleState = runtimeStatus.lifecycleState;
    status.ready = runtimeStatus.ready;
    status.degraded = runtimeStatus.degraded;
    status.millisecondsPerTick = runtimeStatus.millisecondsPerTick;
    status.degradedReasons = runtimeStatus.degradedReasons;

    return status;
}
SystemControlMutationResult SystemControlService::setGlobalLightPower(const bool enabled) const
{
    if (!renderingManager_.setGlobalLightEnabled(enabled))
    {
        return mutationResult(SystemControlMutationOutcome::Conflict);
    }

    return mutationResult(SystemControlMutationOutcome::Updated);
}

SystemControlMutationResult SystemControlService::setGlobalBrightness(const uint32_t brightness) const
{
    if (brightness > lw::Color::MaxComponent)
    {
        return mutationResult(SystemControlMutationOutcome::InvalidRequest);
    }

    if (!renderingManager_.setGlobalBrightness(static_cast<lw::Color::ComponentType>(brightness)))
    {
        return mutationResult(SystemControlMutationOutcome::Conflict);
    }

    return mutationResult(SystemControlMutationOutcome::Updated);
}

SystemControlMutationResult SystemControlService::requestShutdown() const
{
    if (!runtime_.requestOrderlyShutdown())
    {
        return mutationResult(SystemControlMutationOutcome::Conflict);
    }

    return mutationResult(SystemControlMutationOutcome::Accepted);
}

SystemControlMutationResult SystemControlService::requestReboot() const
{
    if (!runtime_.requestReboot())
    {
        return mutationResult(SystemControlMutationOutcome::Conflict);
    }

    return mutationResult(SystemControlMutationOutcome::Accepted);
}

} // namespace lumalink