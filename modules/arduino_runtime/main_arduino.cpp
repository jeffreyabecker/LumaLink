#include "LumaLinkBuild.h"
#include "App.h"

#if LUMALINK_ENTRY_ARDUINO

#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include "Logger.h"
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

void serialBootLogSink(const lumalink::LogEvent& event)
{
    JsonDocument logDocument;
    logDocument["v"] = 1;
    logDocument["ts"] = event.tsMs;
    logDocument["level"] = lumalink::logLevelToken(event.level);
    logDocument["message"] = event.message.c_str();

    if (!event.scope.empty())
    {
        auto scopeArr = logDocument["scope"].to<JsonArray>();
        for (const auto& seg : event.scope)
        {
            scopeArr.add(seg.c_str());
        }
    }

    serializeJson(logDocument, ::Serial);
    ::Serial.println();
}

lumalink::ArduinoBoardIndicator DefaultBoardIndicator;

} // namespace

static void setUp()
{
    Serial.begin(115200);
    auto* logger = lumalink::app.services().find<lumalink::Logger>(lumalink::service_tags::Logger);
    if (logger == nullptr)
    {
        std::terminate();
    }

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
    while (true)
    {
        lumalink::app.loop();
        delay(1);
    }
}

#endif