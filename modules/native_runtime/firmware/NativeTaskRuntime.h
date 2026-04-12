#pragma once

#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

#include "platform/IRuntime.h"

namespace lumalink
{

class NativeTaskRuntime
{
  public:
    using TickCount = IRuntime::TickCount;

     bool start(KernelTaskRegistration& task);
     TickCount currentTickCount() const;
     TickCount millisecondsToTicks(uint32_t milliseconds) const;
    void delay(TickCount ticks) const;
    void yield() const;
    void delayUntil(TickCount& lastWakeTime, TickCount periodTicks) const;
    void requestStop();
    void join();

  private:
    using Clock = std::chrono::steady_clock;

    Clock::time_point startTime_ = Clock::now();
    std::mutex mutex_{};
    std::vector<std::thread> threads_{};
};

} // namespace lumalink

#endif