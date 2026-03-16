#include "modules/serial_control/SerialControlModule.h"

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

SerialControlModule::SerialControlModule() : Module("serial.control", 0, false, true)
{
}

SerialControlModule::~SerialControlModule() = default;

bool SerialControlModule::setup(Kernel& kernel)
{
    (void)kernel;
    return true;
}

bool SerialControlModule::begin(Kernel& kernel)
{
    return kernel.registerTask(
        std::string(name()) + ".io", std::string(name()), [this, &kernel]() { runIoLoop(kernel); },
        SerialControlTaskStackSize, SerialControlTaskPriority, KernelTaskCore::Core0);
}

void SerialControlModule::runIoLoop(Kernel& kernel)
{
#ifdef NATIVE_BUILD
    (void)kernel;
#else
    for (;;)
    {
        pollSerialIo(kernel);
        vTaskDelay(pdMS_TO_TICKS(1));
    }
#endif
}

#ifndef NATIVE_BUILD
void SerialControlModule::pollSerialIo(Kernel& kernel)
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
            kernel.logger().warn("Serial control frame exceeded the configured maximum size",
                                 std::string("module:") + std::string(SerialControlModuleName));
            continue;
        }

        buffer_.push_back(character);
    }
}

void SerialControlModule::processBufferedFrame()
{
    buffer_.clear();
}
#endif

} // namespace PicoLED