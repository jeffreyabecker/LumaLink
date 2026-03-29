#include "modules/serial_control/firmware/SerialControlModule.h"

#include "PicoLedBuild.h"
#include "kernel/Tasks.h"
#include "msgbus/MessageBus.h"
#include "modules/serial_control/firmware/SerialControlStreamFramer.h"
#include "observability/Logger.h"
#include "platform/IByteStream.h"
#include "util/Json.h"

#if PICOLED_PLATFORM_ARDUINO
#include "platform/arduino/ArduinoSerialTransport.h"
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

bool SerialControlModule::initialize(ServiceRegistry& services)
{
    (void)services;
#if PICOLED_PLATFORM_ARDUINO
    serialTransport_ = createArduinoSerialByteChannel();
    if (serialTransport_ != nullptr)
    {
        streamFramer_ = std::make_unique<SerialControlStreamFramer>(*serialTransport_, SerialControlMaxFrameBytes);
    }
#endif
    return true;
}

bool SerialControlModule::configure(ServiceRegistry& services)
{
    logger_ = services.find<Logger>(ServiceRegistry::LoggerServiceTag);
    messageBus_ = services.find<MsgBus::MessageBus>(ServiceRegistry::MessageBusServiceTag);
    Tasks* tasks = services.find<Tasks>(ServiceRegistry::TasksServiceTag);
    if (tasks == nullptr)
    {
        return true;
    }

    return tasks->registerTask(
        std::string(name()) + ".io", std::string(name()), [this]() { runIoLoop(); }, SerialControlTaskStackSize,
        SerialControlTaskPriority, KernelTaskCore::Core0);
}

void SerialControlModule::runIoLoop()
{
#if PICOLED_PLATFORM_ARDUINO
    for (;;)
    {
        pollSerialIo();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
#endif
}

#if PICOLED_PLATFORM_ARDUINO
void SerialControlModule::pollSerialIo()
{
    if (streamFramer_ == nullptr)
    {
        if (logger_ != nullptr)
        {
            logger_->warn("Serial control stream framer was not initialized",
                          std::string("module:") + std::string(SerialControlModuleName));
        }
        return;
    }

    if (messageBus_ == nullptr)
    {
        if (logger_ != nullptr)
        {
            logger_->warn("Serial control message bus was not configured",
                          std::string("module:") + std::string(SerialControlModuleName));
        }
        return;
    }

    streamFramer_->poll([this](const std::string_view messageId, const std::string_view messageEnvelope)
                        { processBufferedFrame(messageId, messageEnvelope); });
}

void SerialControlModule::processBufferedFrame(const std::string_view messageId, const std::string_view messageEnvelope)
{
    JsonDocument requestDocument;
    const auto error = deserializeJson(requestDocument, messageEnvelope.data(), messageEnvelope.size());
    if (error)
    {
        if (logger_ != nullptr)
        {
            logger_->warn("Serial control message envelope was not valid JSON",
                          std::string("module:") + std::string(SerialControlModuleName));
        }
        return;
    }

    const JsonObjectConst requestEnvelope = requestDocument.as<JsonObjectConst>();
    if (requestEnvelope.isNull())
    {
        if (logger_ != nullptr)
        {
            logger_->warn("Serial control message envelope must decode to a JSON object",
                          std::string("module:") + std::string(SerialControlModuleName));
        }
        return;
    }

    JsonDocument responseDocument = messageBus_->dispatchToJsonDocument(messageId, requestEnvelope, SerialSource);
    const JsonObjectConst responseEnvelope = responseDocument.as<JsonObjectConst>();
    const std::string_view responseMessageId =
        responseEnvelope["messageId"].is<const char*>() ? (responseEnvelope["messageId"] | messageId) : messageId;

    std::string responsePayload;
    serializeJson(responseDocument, responsePayload);

    IByteChannel& stream = streamFramer_->stream();
    stream.write(responseMessageId);
    stream.write("\r\n");
    stream.write(responsePayload);
    stream.write("\r\n.\r\n");
    stream.flush();
}
#endif

} // namespace PicoLED