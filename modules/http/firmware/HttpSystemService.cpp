#include "modules/http/firmware/HttpSystemService.h"

namespace PicoLED
{

namespace
{

[[nodiscard]] HttpSystemMutationResult mutationResult(HttpSystemMutationOutcome outcome, uint32_t stateVersion,
                                                      std::optional<uint32_t> previousStateVersion = std::nullopt)
{
    return HttpSystemMutationResult{outcome, stateVersion, previousStateVersion};
}

} // namespace

HttpSystemService::HttpSystemService(RenderingManager& renderingManager, const HardwareManager& hardwareManager,
                                     IRuntimeControlSurface* runtimeControl)
    : renderingManager_(renderingManager), hardwareManager_(hardwareManager), runtimeControl_(runtimeControl)
{
}

RuntimeControlSnapshot HttpSystemService::getRuntimeStatus() const
{
    return runtimeControl_ == nullptr ? RuntimeControlSnapshot{} : runtimeControl_->getRuntimeControlSnapshot();
}

HttpSystemGlobalLightView HttpSystemService::getGlobalLight() const
{
    return HttpSystemGlobalLightView{renderingManager_.globalLightStateVersion(),
                                     renderingManager_.globalLightEnabled(), renderingManager_.globalBrightness()};
}

std::span<const HardwareResourcePool> HttpSystemService::resourcePools() const
{
    return hardwareManager_.resourcePools();
}

std::span<const HardwareAllocation> HttpSystemService::allocations() const
{
    return hardwareManager_.allocations();
}

uint16_t HttpSystemService::allocatedCount(const HardwareResourceType type) const
{
    return hardwareManager_.allocatedCount(type);
}

uint16_t HttpSystemService::availableCount(const HardwareResourceType type) const
{
    return hardwareManager_.availableCount(type);
}

HttpSystemMutationResult HttpSystemService::setGlobalLightPower(const bool enabled) const
{
    const uint32_t previousStateVersion = renderingManager_.globalLightStateVersion();
    if (!renderingManager_.setGlobalLightEnabled(enabled))
    {
        return mutationResult(HttpSystemMutationOutcome::Conflict, renderingManager_.globalLightStateVersion(),
                              previousStateVersion);
    }

    return mutationResult(HttpSystemMutationOutcome::Updated, renderingManager_.globalLightStateVersion(),
                          previousStateVersion);
}

HttpSystemMutationResult HttpSystemService::setGlobalBrightness(const uint32_t brightness) const
{
    if (brightness > Color::MaxComponent)
    {
        return mutationResult(HttpSystemMutationOutcome::InvalidRequest, renderingManager_.globalLightStateVersion());
    }

    const uint32_t previousStateVersion = renderingManager_.globalLightStateVersion();
    if (!renderingManager_.setGlobalBrightness(static_cast<Color::ComponentType>(brightness)))
    {
        return mutationResult(HttpSystemMutationOutcome::Conflict, renderingManager_.globalLightStateVersion(),
                              previousStateVersion);
    }

    return mutationResult(HttpSystemMutationOutcome::Updated, renderingManager_.globalLightStateVersion(),
                          previousStateVersion);
}

HttpSystemMutationResult HttpSystemService::requestShutdown() const
{
    if (runtimeControl_ == nullptr || !runtimeControl_->requestOrderlyShutdown())
    {
        return mutationResult(HttpSystemMutationOutcome::Conflict, 0);
    }

    return mutationResult(HttpSystemMutationOutcome::Accepted,
                          runtimeControl_->getRuntimeControlSnapshot().stateVersion);
}

HttpSystemMutationResult HttpSystemService::requestReboot() const
{
    if (runtimeControl_ == nullptr || !runtimeControl_->requestReboot())
    {
        return mutationResult(HttpSystemMutationOutcome::Conflict, 0);
    }

    return mutationResult(HttpSystemMutationOutcome::Accepted,
                          runtimeControl_->getRuntimeControlSnapshot().stateVersion);
}

} // namespace PicoLED