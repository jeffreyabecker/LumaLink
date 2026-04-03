#pragma once

#include <optional>

#include "kernel/HardwareManager.h"
#include "kernel/RenderingManager.h"
#include "platform/IRuntimeControlSurface.h"

namespace PicoLED
{

struct HttpSystemGlobalLightView
{
    uint32_t stateVersion = 0;
    bool power = true;
    Color::ComponentType brightness = Color::MaxComponent;
};

enum class HttpSystemMutationOutcome
{
    Updated,
    Accepted,
    InvalidRequest,
    Conflict,
};

struct HttpSystemMutationResult
{
    HttpSystemMutationOutcome outcome = HttpSystemMutationOutcome::Conflict;
    uint32_t stateVersion = 0;
    std::optional<uint32_t> previousStateVersion = std::nullopt;
};

class HttpSystemService
{
  public:
    HttpSystemService(RenderingManager& renderingManager, const HardwareManager& hardwareManager,
                      IRuntimeControlSurface* runtimeControl);

    [[nodiscard]] RuntimeControlSnapshot getRuntimeStatus() const;
    [[nodiscard]] HttpSystemGlobalLightView getGlobalLight() const;
    [[nodiscard]] std::span<const HardwareResourcePool> resourcePools() const;
    [[nodiscard]] std::span<const HardwareAllocation> allocations() const;
    [[nodiscard]] uint16_t allocatedCount(HardwareResourceType type) const;
    [[nodiscard]] uint16_t availableCount(HardwareResourceType type) const;
    [[nodiscard]] HttpSystemMutationResult setGlobalLightPower(bool enabled) const;
    [[nodiscard]] HttpSystemMutationResult setGlobalBrightness(uint32_t brightness) const;
    [[nodiscard]] HttpSystemMutationResult requestShutdown() const;
    [[nodiscard]] HttpSystemMutationResult requestReboot() const;

  private:
    RenderingManager& renderingManager_;
    const HardwareManager& hardwareManager_;
    IRuntimeControlSurface* runtimeControl_ = nullptr;
};

} // namespace PicoLED