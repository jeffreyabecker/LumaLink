#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "platform/IRuntime.h"

namespace lumalink
{

enum class KernelTaskCore : int8_t
{
    Any = -1,
    Core0 = 0,
    Core1 = 1,
};

class TaskContext
{
  public:
        using TickCount = IRuntime::TickCount;

        explicit TaskContext(IRuntime* runtime = nullptr) : runtime_(runtime) {}

        void setRuntime(IRuntime* runtime) { runtime_ = runtime; }

    void requestStop() { stopRequested_.store(true); }

     bool stopRequested() const { return stopRequested_.load(); }

     TickCount currentTickCount() const { return runtime_ == nullptr ? 0 : runtime_->currentTickCount(); }

     TickCount millisecondsToTicks(const uint32_t milliseconds) const
    {
        return runtime_ == nullptr ? 0 : runtime_->millisecondsToTicks(milliseconds);
    }

    void delay(const TickCount ticks) const
    {
        if (runtime_ != nullptr)
        {
            runtime_->delay(ticks);
        }
    }

    void yield() const
    {
        if (runtime_ != nullptr)
        {
            runtime_->yield();
        }
    }

    void delayMs(const uint32_t milliseconds) const { delay(millisecondsToTicks(milliseconds)); }

    void delayUntil(TickCount& lastWakeTime, const TickCount periodTicks) const
    {
        if (runtime_ != nullptr)
        {
            runtime_->delayUntil(lastWakeTime, periodTicks);
        }
    }

  private:
        IRuntime* runtime_ = nullptr;
    std::atomic<bool> stopRequested_ = false;
};

struct KernelTaskRegistration
{
    using TaskFunction = std::function<void(TaskContext&)>;

    std::string name;
    std::string owner;
    uint32_t stackSizeWords = 2048;
    uint32_t priority = 1;
    KernelTaskCore coreAffinity = KernelTaskCore::Any;
    void (*entryPoint)(void*) = nullptr;
    void* context = nullptr;
    std::unique_ptr<TaskFunction> taskFunction{};
    std::unique_ptr<TaskContext> taskContext{};
    bool started = false;
    void* nativeHandle = nullptr;

     bool hasEntryPoint() const { return entryPoint != nullptr; }
     bool hasTaskFunction() const { return taskFunction != nullptr && static_cast<bool>(*taskFunction); }
};
class Tasks
{
  public:
        explicit Tasks(IRuntime* runtime = nullptr);

        void setRuntime(IRuntime* runtime);
     bool registerTask(KernelTaskRegistration task);
     bool registerTask(std::string name, std::string owner, std::function<void(TaskContext&)> taskFunction,
                                    uint32_t stackSizeWords = 2048, uint32_t priority = 1,
                                    KernelTaskCore coreAffinity = KernelTaskCore::Any);
     std::span<const KernelTaskRegistration> registrations() const;
     bool hasTask(std::string_view name) const;
     bool isTaskStarted(std::string_view name) const;
     bool startAll();
    void requestStop();
    void join();
     bool unregisterPendingByOwner(std::string_view owner);

  private:
     KernelTaskRegistration* findTask(std::string_view name);
     const KernelTaskRegistration* findTask(std::string_view name) const;

    IRuntime* runtime_ = nullptr;
    bool started_ = false;
    std::vector<KernelTaskRegistration> registrations_{};
};

} // namespace lumalink