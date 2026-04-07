#pragma once

#include "PicoLedBuild.h"

#if LUMALINK_PLATFORM_ARDUINO

#include "kernel/Tasks.h"

namespace PicoLED
{

class FreeRTOSTaskRuntime final : public ITaskRuntime
{
  public:
    [[nodiscard]] bool start(KernelTaskRegistration& task) override;
    [[nodiscard]] TickCount currentTickCount() const override;
    [[nodiscard]] TickCount millisecondsToTicks(uint32_t milliseconds) const override;
    void delay(TickCount ticks) const override;
    void delayUntil(TickCount& lastWakeTime, TickCount periodTicks) const override;
    void requestStop() override;
    void join() override;
};

} // namespace PicoLED

#endif