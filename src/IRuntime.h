#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "ThreadSafeQueue.h"
#include "render/RenderCommand.h"
#include "render/RenderCommandQueue.h"
#include "render/RenderTiming.h"

namespace lumalink
{

struct KernelTaskRegistration;

struct RuntimeControlSnapshot
{
    std::string lifecycleState;
    bool ready = false;
    bool degraded = false;
    uint32_t millisecondsPerTick = render::RenderTickPeriodMs;
    std::vector<std::string> degradedReasons{};
};

class IRuntime
{
  public:
    using TickCount = uint32_t;

    virtual ~IRuntime() = default;

    virtual bool start(KernelTaskRegistration& task) = 0;
    virtual TickCount currentTickCount() const = 0;
    virtual TickCount millisecondsToTicks(uint32_t milliseconds) const = 0;
    virtual void delay(TickCount ticks) const = 0;
    virtual void yield() const = 0;
    virtual void delayUntil(TickCount& lastWakeTime, TickCount periodTicks) const = 0;
    virtual void requestStop() = 0;
    virtual void join() = 0;
    virtual void abort(std::string_view reason) = 0;
    virtual RuntimeControlSnapshot getRuntimeControlSnapshot() const = 0;
    virtual bool requestOrderlyShutdown() = 0;
    virtual bool requestReboot() = 0;
    virtual std::unique_ptr<ThreadSafeQueue<RenderCommandBatch>> createRenderCommandQueue() = 0;

};

} // namespace lumalink