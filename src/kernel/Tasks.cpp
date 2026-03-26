#include "kernel/Tasks.h"

#include "PicoLedBuild.h"
#include <algorithm>

#if PICOLED_RUNTIME_FREERTOS
#include "util/FreeRTOS.h"
#include <task.h>
#endif

namespace PicoLED
{

namespace
{

[[nodiscard]] bool isValidTaskCoreAffinity(const KernelTaskCore coreAffinity)
{
    switch (coreAffinity)
    {
        case KernelTaskCore::Any:
        case KernelTaskCore::Core0:
        case KernelTaskCore::Core1:
            return true;
    }

    return false;
}

#if PICOLED_RUNTIME_FREERTOS
void invokeKernelTaskFunction(void* context)
{
    auto* taskFunction = static_cast<KernelTaskRegistration::TaskFunction*>(context);
    if (taskFunction == nullptr || !static_cast<bool>(*taskFunction))
    {
        vTaskDelete(nullptr);
        return;
    }

    (*taskFunction)();
    vTaskDelete(nullptr);
}

[[nodiscard]] BaseType_t startKernelTask(KernelTaskRegistration& task)
{
    TaskHandle_t handle = nullptr;

    void (*entryPoint)(void*) = task.entryPoint;
    void* context = task.context;
    if (task.hasTaskFunction())
    {
        entryPoint = &invokeKernelTaskFunction;
        context = task.taskFunction.get();
    }

#if (configNUMBER_OF_CORES > 1) && (configUSE_CORE_AFFINITY == 1)
    UBaseType_t coreAffinityMask = tskNO_AFFINITY;
    if (task.coreAffinity == KernelTaskCore::Core0)
    {
        coreAffinityMask = static_cast<UBaseType_t>(1U << 0);
    }
    else if (task.coreAffinity == KernelTaskCore::Core1)
    {
        coreAffinityMask = static_cast<UBaseType_t>(1U << 1);
    }

    const BaseType_t result = xTaskCreateAffinitySet(entryPoint, task.name.c_str(), task.stackSizeWords, context,
                                                     task.priority, coreAffinityMask, &handle);
#else
    const BaseType_t result =
        xTaskCreate(entryPoint, task.name.c_str(), task.stackSizeWords, context, task.priority, &handle);
#endif

    if (result != pdPASS)
    {
        return result;
    }

    task.started = true;
    task.nativeHandle = handle;
    return result;
}
#endif

} // namespace

bool Tasks::registerTask(KernelTaskRegistration task)
{
    if (task.name.empty() || task.owner.empty() || (!task.hasEntryPoint() && !task.hasTaskFunction()))
    {
        return false;
    }

    if (!isValidTaskCoreAffinity(task.coreAffinity) || findTask(task.name) != nullptr)
    {
        return false;
    }

    registrations_.push_back(std::move(task));
    if (!started_)
    {
        return true;
    }

    KernelTaskRegistration& registeredTask = registrations_.back();

#if PICOLED_RUNTIME_HOST
    registeredTask.started = true;
    registeredTask.nativeHandle = reinterpret_cast<void*>(1);
    return true;
#else
    if (startKernelTask(registeredTask) != pdPASS)
    {
        registrations_.pop_back();
        return false;
    }

    return true;
#endif
}

bool Tasks::registerTask(std::string name, std::string owner, std::function<void()> taskFunction,
                         const uint32_t stackSizeWords, const uint32_t priority,
                         const KernelTaskCore coreAffinity)
{
    if (!static_cast<bool>(taskFunction))
    {
        return false;
    }

    KernelTaskRegistration task;
    task.name = std::move(name);
    task.owner = std::move(owner);
    task.stackSizeWords = stackSizeWords;
    task.priority = priority;
    task.coreAffinity = coreAffinity;
    task.taskFunction = std::make_unique<KernelTaskRegistration::TaskFunction>(std::move(taskFunction));
    return registerTask(std::move(task));
}

std::span<const KernelTaskRegistration> Tasks::registrations() const
{
    return std::span<const KernelTaskRegistration>(registrations_.data(), registrations_.size());
}

bool Tasks::hasTask(const std::string_view name) const
{
    return findTask(name) != nullptr;
}

bool Tasks::isTaskStarted(const std::string_view name) const
{
    const KernelTaskRegistration* task = findTask(name);
    return task != nullptr && task->started;
}

bool Tasks::startAll()
{
    if (started_)
    {
        return true;
    }

    for (KernelTaskRegistration& task : registrations_)
    {
        if (task.started)
        {
            continue;
        }

#if PICOLED_RUNTIME_HOST
        task.started = true;
        task.nativeHandle = reinterpret_cast<void*>(1);
#else
        if (startKernelTask(task) != pdPASS)
        {
            return false;
        }
#endif
    }

    started_ = true;
    return true;
}

bool Tasks::unregisterPendingByOwner(const std::string_view owner)
{
    const std::size_t before = registrations_.size();
    registrations_.erase(
        std::remove_if(registrations_.begin(), registrations_.end(),
                       [owner](const KernelTaskRegistration& task) { return task.owner == owner && !task.started; }),
        registrations_.end());
    return registrations_.size() != before;
}

KernelTaskRegistration* Tasks::findTask(const std::string_view name)
{
    for (KernelTaskRegistration& task : registrations_)
    {
        if (task.name == name)
        {
            return &task;
        }
    }

    return nullptr;
}

const KernelTaskRegistration* Tasks::findTask(const std::string_view name) const
{
    for (const KernelTaskRegistration& task : registrations_)
    {
        if (task.name == name)
        {
            return &task;
        }
    }

    return nullptr;
}

} // namespace PicoLED