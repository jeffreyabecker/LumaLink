#pragma once

#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

#include "kernel/Tasks.h"

namespace lumalink
{

class NativeTaskRuntime : public ITaskRuntime
{
  public:
    [[nodiscard]] bool start(KernelTaskRegistration& task) override;
    [[nodiscard]] TickCount currentTickCount() const override;
    [[nodiscard]] TickCount millisecondsToTicks(uint32_t milliseconds) const override;
    void delay(TickCount ticks) const override;
    void yield() const override;
    void delayUntil(TickCount& lastWakeTime, TickCount periodTicks) const override;
    void requestStop() override;
    void join() override;

  private:
    using Clock = std::chrono::steady_clock;

    Clock::time_point startTime_ = Clock::now();
    std::mutex mutex_{};
    std::vector<std::thread> threads_{};
};

} // namespace lumalink

#endif