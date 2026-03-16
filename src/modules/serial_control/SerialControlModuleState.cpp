#include "modules/serial_control/SerialControlModuleState.h"

#include <utility>

#include "kernel/Kernel.h"
#include "observability/Logger.h"

#ifndef NATIVE_BUILD
#include <Arduino.h>
#include "util/FreeRTOS.h"
#include <task.h>
#endif

namespace PicoLED
{

namespace
{

#ifndef PICOLED_SERIAL_CONTROL_TASK_STACK_SIZE
#define PICOLED_SERIAL_CONTROL_TASK_STACK_SIZE (4096)
#endif
static constexpr uint32_t SerialControlTaskStackSize = PICOLED_SERIAL_CONTROL_TASK_STACK_SIZE;

#ifndef PICOLED_SERIAL_CONTROL_TASK_PRIORITY
#define PICOLED_SERIAL_CONTROL_TASK_PRIORITY (1)
#endif
static constexpr uint32_t SerialControlTaskPriority = PICOLED_SERIAL_CONTROL_TASK_PRIORITY;

#ifndef PICOLED_SERIAL_CONTROL_MAX_FRAME_BYTES
#define PICOLED_SERIAL_CONTROL_MAX_FRAME_BYTES (512)
#endif
static constexpr std::size_t SerialControlMaxFrameBytes = PICOLED_SERIAL_CONTROL_MAX_FRAME_BYTES;

static constexpr std::string_view SerialControlModuleName = "serial.control";

} // namespace

void SerialControlModuleState::bind(Kernel& kernel)
{
    kernel_ = &kernel;
}

bool SerialControlModuleState::registerIoTask(Kernel& kernel, const std::string_view owner)
{
    bind(kernel);

    KernelTaskRegistration task;
    task.name = std::string(owner) + ".io";
    task.owner = std::string(owner);
    task.stackSizeWords = SerialControlTaskStackSize;
    task.priority = SerialControlTaskPriority;
    task.coreAffinity = KernelTaskCore::Core0;
    task.entryPoint = &SerialControlModuleState::taskEntryPoint;
    task.context = this;
    return kernel.registerTask(std::move(task));
}

void SerialControlModuleState::taskEntryPoint(void* context)
{
#ifdef NATIVE_BUILD
    (void)context;
#else
    auto* state = static_cast<SerialControlModuleState*>(context);
    if (state == nullptr)
    {
        vTaskDelete(nullptr);
        return;
    }

    for (;;)
    {
        state->pollSerialIo();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
#endif
}

#ifndef NATIVE_BUILD
void SerialControlModuleState::pollSerialIo()
{
    while (Serial.available() > 0)
    {
        const int value = Serial.read();
        if (value < 0)
        {
            return;
        }

        const char character = static_cast<char>(value);
        if (droppingFrame_)
        {
            if (character == '\n')
            {
                droppingFrame_ = false;
            }
            continue;
        }

        if (character == '\r')
        {
            continue;
        }

        if (character == '\n')
        {
            processBufferedFrame();
            continue;
        }

        if (buffer_.size() >= SerialControlMaxFrameBytes)
        {
            buffer_.clear();
            droppingFrame_ = true;
            if (kernel_ != nullptr)
            {
                kernel_->logger().warn("Serial control frame exceeded the configured maximum size",
                                       std::string("module:") + std::string(SerialControlModuleName));
            }
            continue;
        }

        buffer_.push_back(character);
    }
}

void SerialControlModuleState::processBufferedFrame()
{
    buffer_.clear();
}
#endif

} // namespace PicoLED