#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_ARDUINO

#include "platform/RuntimeBootstrap.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <LumaLinkPlatform.h>

#include "App.h"
#include "observability/BootLog.h"
#include "platform/arduino/ArduinoBoardIndicator.h"
#include "platform/arduino/FreeRTOSTaskRuntime.h"
#include "util/Time.h"

namespace
{

uint32_t arduinoTimeProvider()
{
    return static_cast<uint32_t>(millis());
}

void serialBootLogSink(const LumaLink::LogEvent& event)
{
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
}

lumalink::platform::arduino::ArduinoFS DefaultFileSystem(LittleFS);
LumaLink::Logger DefaultLogger(LumaLink::currentTimeMs);
LumaLink::ArduinoBoardIndicator DefaultBoardIndicator;
LumaLink::FreeRTOSTaskRuntime DefaultTaskRuntime;

} // namespace

namespace LumaLink
{

App app(AppDependencies{DefaultLogger, DefaultFileSystem, "/config", &DefaultTaskRuntime, nullptr, 80});

namespace Platform
{

void installTimeProvider()
{
    setTimeProvider(arduinoTimeProvider);
}

void prepareAppStartup(Logger& logger)
{
    Serial.begin(115200);
    installBootLogSink(logger, serialBootLogSink);

    (void)LittleFS.begin();

    DefaultBoardIndicator.begin();
    DefaultBoardIndicator.setActive(true);
}

} // namespace Platform

} // namespace LumaLink

#endif