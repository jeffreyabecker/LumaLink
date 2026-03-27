#include "PicoLedBuild.h"

#if PICOLED_PLATFORM_NATIVE

#include "platform/native/NativeTaskRuntime.h"

#include <cstdint>

namespace PicoLED
{

bool NativeTaskRuntime::start(KernelTaskRegistration& task)
{
    if (!task.hasEntryPoint() && !task.hasTaskFunction())
    {
        return false;
    }

    std::scoped_lock lock(mutex_);

    if (task.stoppableTaskFunction != nullptr && static_cast<bool>(*task.stoppableTaskFunction))
    {
        threads_.emplace_back([callback = task.stoppableTaskFunction.get()](std::stop_token stopToken)
                              { (*callback)(stopToken); });
    }
    else if (task.taskFunction != nullptr && static_cast<bool>(*task.taskFunction))
    {
        threads_.emplace_back([callback = task.taskFunction.get()](std::stop_token)
                              { (*callback)(); });
    }
    else
    {
        threads_.emplace_back([entryPoint = task.entryPoint, context = task.context](std::stop_token)
                              { entryPoint(context); });
    }

    task.started = true;
    task.nativeHandle = reinterpret_cast<void*>(static_cast<uintptr_t>(threads_.size()));
    return true;
}

void NativeTaskRuntime::requestStop()
{
    std::scoped_lock lock(mutex_);
    for (std::jthread& thread : threads_)
    {
        thread.request_stop();
    }
}

void NativeTaskRuntime::join()
{
    std::vector<std::jthread> threads;
    {
        std::scoped_lock lock(mutex_);
        threads.swap(threads_);
    }

    threads.clear();
}

} // namespace PicoLED

#endif