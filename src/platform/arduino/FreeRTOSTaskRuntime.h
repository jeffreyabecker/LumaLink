#pragma once

#include "PicoLedBuild.h"

#if PICOLED_PLATFORM_ARDUINO

#include "kernel/Tasks.h"

namespace PicoLED
{

class FreeRTOSTaskRuntime final : public ITaskRuntime
{
  public:
    [[nodiscard]] bool start(KernelTaskRegistration& task) override;
    void requestStop() override;
    void join() override;
};

} // namespace PicoLED

#endif