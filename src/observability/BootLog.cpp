#include "observability/BootLog.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "PicoLedConfig.h"

namespace PicoLED
{

namespace
{

void serialBootLogSink(const LogEvent& event)
{
#if defined(NATIVE_BUILD) || !defined(ARDUINO)
    nilLogSink(event);
#else
    JsonDocument logDocument;
    logDocument["v"] = 1;
    logDocument["correlationId"] = event.correlationId;
    logDocument["ts"] = event.tsMs;
    logDocument["level"] = logLevelName(event.level);
    logDocument["message"] = event.message.c_str();

    if (event.scope.has_value())
    {
        logDocument["scope"] = event.scope->c_str();
    }

    serializeJson(logDocument, ::Serial);
    ::Serial.println();
#endif
}

} // namespace

void installBootLogSink(Logger& logger)
{
    switch (static_cast<LogSinkKind>(BootLogSink))
    {
        case LogSinkKind::Nil:
            logger.setSink(nilLogSink);
            return;
        case LogSinkKind::Serial:
            logger.setSink(serialBootLogSink);
            return;
    }

    logger.setSink(serialBootLogSink);
}

} // namespace PicoLED