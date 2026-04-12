#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include "NativeTaskRuntime.h"

#include <chrono>
#include <cstdint>

#include "kernel/Tasks.h"

namespace lumalink
{

bool NativeTaskRuntime::start(KernelTaskRegistration& task)
{
    if (!task.hasEntryPoint() && !task.hasTaskFunction())
    {
        return false;
    }

    std::scoped_lock lock(mutex_);

    if (task.taskFunction != nullptr && static_cast<bool>(*task.taskFunction) && task.taskContext != nullptr)
    {
        threads_.emplace_back([callback = task.taskFunction.get(), taskContext = task.taskContext.get()]
                              { (*callback)(*taskContext); });
    }
    else
    {
        threads_.emplace_back([entryPoint = task.entryPoint, context = task.context] { entryPoint(context); });
    }

    task.started = true;
    task.nativeHandle = reinterpret_cast<void*>(static_cast<uintptr_t>(threads_.size()));
    return true;
}

NativeTaskRuntime::TickCount NativeTaskRuntime::currentTickCount() const
{
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - startTime_);
    return static_cast<TickCount>(elapsed.count());
}

NativeTaskRuntime::TickCount NativeTaskRuntime::millisecondsToTicks(const uint32_t milliseconds) const
{
    return milliseconds;
}

void NativeTaskRuntime::delay(const TickCount ticks) const
{
    std::this_thread::sleep_for(std::chrono::milliseconds(ticks));
}

void NativeTaskRuntime::yield() const
{
}

void NativeTaskRuntime::delayUntil(TickCount& lastWakeTime, const TickCount periodTicks) const
{
    const TickCount nextWakeTime = lastWakeTime + periodTicks;
    std::this_thread::sleep_until(startTime_ + std::chrono::milliseconds(nextWakeTime));
    lastWakeTime = nextWakeTime;
}

void NativeTaskRuntime::requestStop()
{
}

void NativeTaskRuntime::join()
{
    std::vector<std::thread> threads;
    {
        std::scoped_lock lock(mutex_);
        threads.swap(threads_);
    }

    for (std::thread& thread : threads)
    {
        if (thread.joinable())
        {
            thread.join();
        }
    }
}

} // namespace lumalink

#endif