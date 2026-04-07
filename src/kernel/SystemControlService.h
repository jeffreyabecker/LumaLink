#pragma once

#include <optional>

#include "kernel/HardwareManager.h"
#include "kernel/RenderingManager.h"
#include "platform/IRuntimeControlSurface.h"

namespace lumalink
{

struct SystemGlobalLightView
{
    uint32_t stateVersion = 0;
    bool power = true;
    lw::Color::ComponentType brightness = lw::Color::MaxComponent;
};

enum class SystemControlMutationOutcome
{
    Updated,
    Accepted,
    InvalidRequest,
    Conflict,
};

struct SystemControlMutationResult
{
    SystemControlMutationOutcome outcome = SystemControlMutationOutcome::Conflict;
    uint32_t stateVersion = 0;
    std::optional<uint32_t> previousStateVersion = std::nullopt;
};

class SystemControlService
{
  public:
    SystemControlService(RenderingManager& renderingManager, const HardwareManager& hardwareManager,
                         IRuntimeControlSurface* runtimeControl);

    [[nodiscard]] RuntimeControlSnapshot getRuntimeStatus() const;
    [[nodiscard]] SystemGlobalLightView getGlobalLight() const;
    [[nodiscard]] std::span<const HardwareResourcePool> resourcePools() const;
    [[nodiscard]] std::span<const HardwareAllocation> allocations() const;
    [[nodiscard]] uint16_t allocatedCount(HardwareResourceType type) const;
    [[nodiscard]] uint16_t availableCount(HardwareResourceType type) const;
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