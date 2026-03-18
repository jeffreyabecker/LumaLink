#include "modules/serial_control/SerialControlModule.h"

#include "kernel/Kernel.h"
#include "modules/serial_control/SerialControlStreamFramer.h"
#include "observability/Logger.h"
#include "util/Json.h"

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

SerialControlModule::SerialControlModule() : Module("serial.control", 0, false)
{
}

SerialControlModule::~SerialControlModule() = default;

bool SerialControlModule::initialize(Kernel& kernel)
{
    (void)kernel;
#ifndef NATIVE_BUILD
    streamFramer_ = std::make_unique<SerialControlStreamFramer>(Serial, SerialControlMaxFrameBytes);
#endif
    return true;
}

bool SerialControlModule::configure(Kernel& kernel)
{
    (void)kernel;
    return true;
}

bool SerialControlModule::run(Kernel& kernel)
{
    return kernel.tasks().registerTask(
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
    if (streamFramer_ == nullptr)
    {
        kernel.logger().warn("Serial control stream framer was not initialized",
                             std::string("module:") + std::string(SerialControlModuleName));
        return;
    }

    streamFramer_->poll([this, &kernel](const std::string_view messageId, const std::string_view messageEnvelope)
                        { processBufferedFrame(kernel, messageId, messageEnvelope); });
}

void SerialControlModule::processBufferedFrame(Kernel& kernel, const std::string_view messageId,
                                               const std::string_view messageEnvelope)
{
    JsonDocument requestDocument;
    const auto error = deserializeJson(requestDocument, messageEnvelope.data(), messageEnvelope.size());
    if (error)
    {
        kernel.logger().warn("Serial control message envelope was not valid JSON",
                             std::string("module:") + std::string(SerialControlModuleName));
        return;
    }

    const JsonObjectConst requestEnvelope = requestDocument.as<JsonObjectConst>();
    if (requestEnvelope.isNull())
    {
        kernel.logger().warn("Serial control message envelope must decode to a JSON object",
                             std::string("module:") + std::string(SerialControlModuleName));
        return;
    }

    JsonDocument responseDocument =
        kernel.messageBus().dispatchToJsonDocument(messageId, requestEnvelope, SerialSource);
    const JsonObjectConst responseEnvelope = responseDocument.as<JsonObjectConst>();
    const std::string_view responseMessageId =
        responseEnvelope["messageId"].is<const char*>() ? (responseEnvelope["messageId"] | messageId) : messageId;

    arduino::Stream& stream = streamFramer_->stream();
    stream.print(responseMessageId.data());
    stream.print("\r\n");
    serializeJson(responseDocument, stream);
    stream.print("\r\n.\r\n");
}
#endif

} // namespace PicoLED