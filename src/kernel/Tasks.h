#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <stop_token>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace PicoLED
{

enum class KernelTaskCore : int8_t
{
    Any = -1,
    Core0 = 0,
    Core1 = 1,
};

struct KernelTaskRegistration
{
    using TaskFunction = std::function<void()>;
  using StoppableTaskFunction = std::function<void(std::stop_token)>;

    std::string name;
    std::string owner;
    uint32_t stackSizeWords = 2048;
    uint32_t priority = 1;
    KernelTaskCore coreAffinity = KernelTaskCore::Any;
    void (*entryPoint)(void*) = nullptr;
    void* context = nullptr;
    std::unique_ptr<TaskFunction> taskFunction{};
    std::unique_ptr<StoppableTaskFunction> stoppableTaskFunction{};
    bool started = false;
    void* nativeHandle = nullptr;

    [[nodiscard]] bool hasEntryPoint() const { return entryPoint != nullptr; }
    [[nodiscard]] bool hasTaskFunction() const
    {
        return (taskFunction != nullptr && static_cast<bool>(*taskFunction)) ||
               (stoppableTaskFunction != nullptr && static_cast<bool>(*stoppableTaskFunction));
    }
};

class ITaskRuntime
{
  public:
    virtual ~ITaskRuntime() = default;

    [[nodiscard]] virtual bool start(KernelTaskRegistration& task) = 0;
    virtual void requestStop() = 0;
    virtual void join() = 0;
};

class Tasks
{
  public:
    explicit Tasks(ITaskRuntime* runtime = nullptr);

    void setRuntime(ITaskRuntime* runtime);
    [[nodiscard]] bool registerTask(KernelTaskRegistration task);
    [[nodiscard]] bool registerTask(std::string name, std::string owner, std::function<void()> taskFunction,
                                    uint32_t stackSizeWords = 2048, uint32_t priority = 1,
                                    KernelTaskCore coreAffinity = KernelTaskCore::Any);
    [[nodiscard]] bool registerTask(std::string name, std::string owner,
                                    std::function<void(std::stop_token)> taskFunction,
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

} // namespace PicoLED