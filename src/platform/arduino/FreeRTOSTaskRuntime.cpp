#include "PicoLedBuild.h"

#if PICOLED_PLATFORM_ARDUINO

#include "platform/arduino/FreeRTOSTaskRuntime.h"

#include <FreeRTOS.h>
#include <task.h>

namespace PicoLED
{

namespace
{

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

void invokeKernelStoppableTaskFunction(void* context)
{
    auto* taskFunction = static_cast<KernelTaskRegistration::StoppableTaskFunction*>(context);
    if (taskFunction == nullptr || !static_cast<bool>(*taskFunction))
    {
        vTaskDelete(nullptr);
        return;
    }

    std::stop_source stopSource;
    (*taskFunction)(stopSource.get_token());
    vTaskDelete(nullptr);
}

} // namespace

bool FreeRTOSTaskRuntime::start(KernelTaskRegistration& task)
{
    if (!task.hasEntryPoint() && !task.hasTaskFunction())
    {
        return false;
    }

    TaskHandle_t handle = nullptr;

    void (*entryPoint)(void*) = task.entryPoint;
    void* context = task.context;
    if (task.stoppableTaskFunction != nullptr && static_cast<bool>(*task.stoppableTaskFunction))
    {
        entryPoint = &invokeKernelStoppableTaskFunction;
        context = task.stoppableTaskFunction.get();
    }
    else if (task.taskFunction != nullptr && static_cast<bool>(*task.taskFunction))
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
        return false;
    }

    task.started = true;
    task.nativeHandle = handle;
    return true;
}

void FreeRTOSTaskRuntime::requestStop()
{
}

void FreeRTOSTaskRuntime::join()
{
}

} // namespace PicoLED

#endif