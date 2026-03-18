#pragma once

#include <cstdint>
#include <functional>
#include <memory>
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

    std::string name;
    std::string owner;
    uint32_t stackSizeWords = 2048;
    uint32_t priority = 1;
    KernelTaskCore coreAffinity = KernelTaskCore::Any;
    void (*entryPoint)(void*) = nullptr;
    void* context = nullptr;
    std::unique_ptr<TaskFunction> taskFunction{};
    bool started = false;
    void* nativeHandle = nullptr;

    [[nodiscard]] bool hasEntryPoint() const { return entryPoint != nullptr; }
    [[nodiscard]] bool hasTaskFunction() const { return taskFunction != nullptr && static_cast<bool>(*taskFunction); }
};

class Tasks
{
  public:
    [[nodiscard]] bool registerTask(KernelTaskRegistration task);
    [[nodiscard]] bool registerTask(std::string name, std::string owner, std::function<void()> taskFunction,
                                    uint32_t stackSizeWords = 2048, uint32_t priority = 1,
                                    KernelTaskCore coreAffinity = KernelTaskCore::Any);
    [[nodiscard]] std::span<const KernelTaskRegistration> registrations() const;
    [[nodiscard]] bool hasTask(std::string_view name) const;
    [[nodiscard]] bool isTaskStarted(std::string_view name) const;
    [[nodiscard]] bool startAll();
    [[nodiscard]] bool unregisterPendingByOwner(std::string_view owner);

  private:
    [[nodiscard]] KernelTaskRegistration* findTask(std::string_view name);
    [[nodiscard]] const KernelTaskRegistration* findTask(std::string_view name) const;

    bool started_ = false;
    std::vector<KernelTaskRegistration> registrations_{};
};

} // namespace PicoLED