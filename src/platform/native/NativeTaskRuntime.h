#pragma once

#include "PicoLedBuild.h"

#if PICOLED_PLATFORM_NATIVE

#include <mutex>
#include <thread>
#include <vector>

#include "kernel/Tasks.h"

namespace PicoLED
{

class NativeTaskRuntime : public ITaskRuntime
{
  public:
    [[nodiscard]] bool start(KernelTaskRegistration& task) override;
    void requestStop() override;
    void join() override;

  private:
    std::mutex mutex_{};
    std::vector<std::jthread> threads_{};
};

} // namespace PicoLED

#endif