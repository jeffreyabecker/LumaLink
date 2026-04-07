#include "kernel/SystemControlService.h"

namespace lumalink
{

namespace
{

[[nodiscard]] SystemControlMutationResult mutationResult(SystemControlMutationOutcome outcome, uint32_t stateVersion,
                                                         std::optional<uint32_t> previousStateVersion = std::nullopt)
{
    return SystemControlMutationResult{outcome, stateVersion, previousStateVersion};
}

} // namespace

SystemControlService::SystemControlService(RenderingManager& renderingManager, const HardwareManager& hardwareManager,
                                           IRuntimeControlSurface* runtimeControl)
    : renderingManager_(renderingManager), hardwareManager_(hardwareManager), runtimeControl_(runtimeControl)
{
}

RuntimeControlSnapshot SystemControlService::getRuntimeStatus() const
{
    return runtimeControl_ == nullptr ? RuntimeControlSnapshot{} : runtimeControl_->getRuntimeControlSnapshot();
}

SystemGlobalLightView SystemControlService::getGlobalLight() const
{
    return SystemGlobalLightView{renderingManager_.globalLightStateVersion(), renderingManager_.globalLightEnabled(),
                                 renderingManager_.globalBrightness()};
}

std::span<const HardwareResourcePool> SystemControlService::resourcePools() const
{
    return hardwareManager_.resourcePools();
}

std::span<const HardwareAllocation> SystemControlService::allocations() const
{
    return hardwareManager_.allocations();
}

uint16_t SystemControlService::allocatedCount(const HardwareResourceType type) const
{
    return hardwareManager_.allocatedCount(type);
}

uint16_t SystemControlService::availableCount(const HardwareResourceType type) const
{
    return hardwareManager_.availableCount(type);
}

SystemControlMutationResult SystemControlService::setGlobalLightPower(const bool enabled) const
{
    const uint32_t previousStateVersion = renderingManager_.globalLightStateVersion();
    if (!renderingManager_.setGlobalLightEnabled(enabled))
    {
        return mutationResult(SystemControlMutationOutcome::Conflict, renderingManager_.globalLightStateVersion(),
                              previousStateVersion);
    }

    return mutationResult(SystemControlMutationOutcome::Updated, renderingManager_.globalLightStateVersion(),
                          previousStateVersion);
}

SystemControlMutationResult SystemControlService::setGlobalBrightness(const uint32_t brightness) const
{
    if (brightness > lw::Color::MaxComponent)
    {
        return mutationResult(SystemControlMutationOutcome::InvalidRequest,
                              renderingManager_.globalLightStateVersion());
    }

    const uint32_t previousStateVersion = renderingManager_.globalLightStateVersion();
    if (!renderingManager_.setGlobalBrightness(static_cast<lw::Color::ComponentType>(brightness)))
    {
        return mutationResult(SystemControlMutationOutcome::Conflict, renderingManager_.globalLightStateVersion(),
                              previousStateVersion);
    }

    return mutationResult(SystemControlMutationOutcome::Updated, renderingManager_.globalLightStateVersion(),
                          previousStateVersion);
}

SystemControlMutationResult SystemControlService::requestShutdown() const
{
    if (runtimeControl_ == nullptr || !runtimeControl_->requestOrderlyShutdown())
    {
        return mutationResult(SystemControlMutationOutcome::Conflict, 0);
    }

    return mutationResult(SystemControlMutationOutcome::Accepted,
                          runtimeControl_->getRuntimeControlSnapshot().stateVersion);
}

SystemControlMutationResult SystemControlService::requestReboot() const
{
    if (runtimeControl_ == nullptr || !runtimeControl_->requestReboot())
    {
        return mutationResult(SystemControlMutationOutcome::Conflict, 0);
    }

    return mutationResult(SystemControlMutationOutcome::Accepted,
                          runtimeControl_->getRuntimeControlSnapshot().stateVersion);
}

} // namespace lumalink