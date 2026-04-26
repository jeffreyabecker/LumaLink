#include "LumaLinkBuild.h"
#include "App.h"

#if LUMALINK_ENTRY_ARDUINO

#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include "Logger.h"
#include "LoggerFactory.h"
#include "LumaLinkConfig.h"
#include "ArduinoBoardIndicator.h"
#include "module/ServiceRegistry.h"

namespace
{

enum class LogSinkKind : uint8_t
{
    Nil = 0,
    Serial = 1,
};

constexpr std::string_view logLevelToken(const lumalink::LogLevel value)
{
    switch (value)
    {
        case lumalink::LogLevel::Trace:
            return "trace";

        case lumalink::LogLevel::Debug:
            return "debug";

        case lumalink::LogLevel::Info:
            return "info";

        case lumalink::LogLevel::Warn:
            return "warn";

        case lumalink::LogLevel::Error:
            return "error";

        case lumalink::LogLevel::Critical:
            return "critical";
    }

    return "info";
}

void serialBootLogSink(const lumalink::LogEvent& event)
{
    JsonDocument logDocument;
    const std::string sourceValue(event.source);
    logDocument["v"] = 1;
    logDocument["ts"] = event.timestamp.value;
    logDocument["level"] = logLevelToken(event.level);
    logDocument["source"] = sourceValue.c_str();
    logDocument["message"] = event.message.c_str();

    serializeJson(logDocument, ::Serial);
    ::Serial.println();
}

lumalink::ArduinoBoardIndicator DefaultBoardIndicator;

} // namespace

static void setUp()
{
    Serial.begin(115200);
    auto* loggerFactory = lumalink::app.services().find<lumalink::LoggerFactory>(lumalink::service_tags::LoggerFactory);
    auto* logger = lumalink::app.services().find<lumalink::Logger>(lumalink::service_tags::Logger);

    if (loggerFactory != nullptr)
    {
        loggerFactory->clearSinks();

        switch (static_cast<LogSinkKind>(BootLogSink))
        {
            case LogSinkKind::Nil:
                loggerFactory->addNullSink("arduino.boot.nil");
                break;

            case LogSinkKind::Serial:
            default:
                loggerFactory->addSink(lumalink::LoggerSinkRegistration{
                    .name = "arduino.boot.serial",
                    .sink = serialBootLogSink,
                });
                break;
        }
    }
    else if (logger != nullptr)
    {
        switch (static_cast<LogSinkKind>(BootLogSink))
        {
            case LogSinkKind::Nil:
                logger->setSink(lumalink::nilLogSink);
                break;

            case LogSinkKind::Serial:
            default:
                logger->setSink(serialBootLogSink);
                break;
        }
    }

    if (logger == nullptr)
    {
        std::terminate();
    }

    (void)LittleFS.begin();

    DefaultBoardIndicator.begin();
    DefaultBoardIndicator.setActive(true);

    lumalink::app.setUp();
}

extern "C" void setup()
{
    setUp();
}

void loop()
{
    lumalink::app.start();
    while (true)
    {
        delay(1);
    }
}

#endif