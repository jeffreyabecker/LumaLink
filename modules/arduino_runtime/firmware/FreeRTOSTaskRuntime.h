#pragma once

#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_ARDUINO

#include "IRuntime.h"

#include <string_view>

namespace lumalink
{

class FreeRTOSTaskRuntime final : public IRuntime
{
  public:
    bool start(KernelTaskRegistration& task) override;
    TickCount currentTickCount() const override;
    TickCount millisecondsToTicks(uint32_t milliseconds) const override;
    void delay(TickCount ticks) const override;
    void yield() const override;
    void delayUntil(TickCount& lastWakeTime, TickCount periodTicks) const override;
    void requestStop() override;
    void join() override;
    void abort(std::string_view reason) override;
    RuntimeControlSnapshot getRuntimeControlSnapshot() const override;
    bool requestOrderlyShutdown() override;
    bool requestReboot() override;
    std::unique_ptr<ThreadSafeQueue<RenderCommandBatch>> createRenderCommandQueue() override;
};

} // namespace lumalink

#endif