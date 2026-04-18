#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_ARDUINO

#include "FreeRTOSTaskRuntime.h"
#include "LumaLinkConfig.h"

#include <FreeRTOS.h>
#include <task.h>

#include <cstdlib>

#include "Tasks.h"
#include "FreeRTOSThreadSafeQueue.h"

namespace lumalink
{

namespace
{

void invokeKernelTaskFunction(void* context)
{
    auto* task = static_cast<KernelTaskRegistration*>(context);
    if (task == nullptr || task->taskFunction == nullptr || !static_cast<bool>(*task->taskFunction) ||
        task->taskContext == nullptr)
    {
        vTaskDelete(nullptr);
        return;
    }

    (*task->taskFunction)(*task->taskContext);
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
    if (task.taskFunction != nullptr && static_cast<bool>(*task.taskFunction) && task.taskContext != nullptr)
    {
        entryPoint = &invokeKernelTaskFunction;
        context = &task;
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

FreeRTOSTaskRuntime::TickCount FreeRTOSTaskRuntime::currentTickCount() const
{
    return static_cast<TickCount>(xTaskGetTickCount());
}

FreeRTOSTaskRuntime::TickCount FreeRTOSTaskRuntime::millisecondsToTicks(const uint32_t milliseconds) const
{
    return static_cast<TickCount>(pdMS_TO_TICKS(milliseconds));
}

void FreeRTOSTaskRuntime::delay(const TickCount ticks) const
{
    vTaskDelay(static_cast<TickType_t>(ticks));
}

void FreeRTOSTaskRuntime::yield() const
{
    vTaskDelay(static_cast<TickType_t>(1));
}

void FreeRTOSTaskRuntime::delayUntil(TickCount& lastWakeTime, const TickCount periodTicks) const
{
    TickType_t nativeLastWakeTime = static_cast<TickType_t>(lastWakeTime);
    vTaskDelayUntil(&nativeLastWakeTime, static_cast<TickType_t>(periodTicks));
    lastWakeTime = static_cast<TickCount>(nativeLastWakeTime);
}

void FreeRTOSTaskRuntime::requestStop()
{
}

void FreeRTOSTaskRuntime::join()
{
}

void FreeRTOSTaskRuntime::abort(std::string_view)
{
    configASSERT(false);
    std::abort();
}

RuntimeControlSnapshot FreeRTOSTaskRuntime::getRuntimeControlSnapshot() const
{
    RuntimeControlSnapshot snapshot;
    snapshot.lifecycleState = "Running";
    snapshot.ready = true;
    snapshot.millisecondsPerTick = render::RenderTickPeriodMs;
    return snapshot;
}

bool FreeRTOSTaskRuntime::requestOrderlyShutdown()
{
    return false;
}

bool FreeRTOSTaskRuntime::requestReboot()
{
    return false;
}

std::unique_ptr<ThreadSafeQueue<RenderCommandBatch>> FreeRTOSTaskRuntime::createRenderCommandQueue()
{
    return std::make_unique<FreeRTOSThreadSafeQueue<RenderCommandBatch>>(
        static_cast<UBaseType_t>(RenderCommandQueueDepth));
}

} // namespace lumalink

#endif