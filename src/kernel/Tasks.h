#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace lumalink
{

enum class KernelTaskCore : int8_t
{
    Any = -1,
    Core0 = 0,
    Core1 = 1,
};

struct KernelTaskRegistration;

class ITaskRuntime
{
  public:
    using TickCount = uint32_t;

    virtual ~ITaskRuntime() = default;

    [[nodiscard]] virtual bool start(KernelTaskRegistration& task) = 0;
    [[nodiscard]] virtual TickCount currentTickCount() const = 0;
    [[nodiscard]] virtual TickCount millisecondsToTicks(uint32_t milliseconds) const = 0;
    virtual void delay(TickCount ticks) const = 0;
    virtual void yield() const = 0;
    virtual void delayUntil(TickCount& lastWakeTime, TickCount periodTicks) const = 0;
    virtual void requestStop() = 0;
    virtual void join() = 0;
};

class TaskContext
{
  public:
    using TickCount = ITaskRuntime::TickCount;

    explicit TaskContext(ITaskRuntime* runtime = nullptr) : runtime_(runtime) {}

    void setRuntime(ITaskRuntime* runtime) { runtime_ = runtime; }

    void requestStop() { stopRequested_.store(true); }

    [[nodiscard]] bool stopRequested() const { return stopRequested_.load(); }

    [[nodiscard]] TickCount currentTickCount() const { return runtime_ == nullptr ? 0 : runtime_->currentTickCount(); }

    [[nodiscard]] TickCount millisecondsToTicks(const uint32_t milliseconds) const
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
    ITaskRuntime* runtime_ = nullptr;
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

    [[nodiscard]] bool hasEntryPoint() const { return entryPoint != nullptr; }
    [[nodiscard]] bool hasTaskFunction() const { return taskFunction != nullptr && static_cast<bool>(*taskFunction); }
};
class Tasks
{
  public:
    explicit Tasks(ITaskRuntime* runtime = nullptr);

    void setRuntime(ITaskRuntime* runtime);
    [[nodiscard]] bool registerTask(KernelTaskRegistration task);
    [[nodiscard]] bool registerTask(std::string name, std::string owner, std::function<void(TaskContext&)> taskFunction,
                                    uint32_t stackSizeWords = 2048, uint32_t priority = 1,
                                    KernelTaskCore coreAffinity = KernelTaskCore::Any);
    [[nodiscard]] std::span<const KernelTaskRegistration> registrations() const;
    [[nodiscard]] bool hasTask(std::string_view name) const;
    [[nodiscard]] bool isTaskStarted(std::string_view name) const;
    [[nodiscard]] bool startAll();
    void requestStop();
    void join();
    [[nodiscard]] bool unregisterPendingByOwner(std::string_view owner);

  private:
    [[nodiscard]] KernelTaskRegistration* findTask(std::string_view name);
    [[nodiscard]] const KernelTaskRegistration* findTask(std::string_view name) const;

    ITaskRuntime* runtime_ = nullptr;
    bool started_ = false;
    std::vector<KernelTaskRegistration> registrations_{};
};

} // namespace lumalink