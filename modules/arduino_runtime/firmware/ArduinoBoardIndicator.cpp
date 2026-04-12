#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_ARDUINO

#include "ArduinoBoardIndicator.h"

#include <Arduino.h>

namespace lumalink
{

void ArduinoBoardIndicator::begin()
{
#ifdef ARDUINO_BUILD
    pinMode(LED_BUILTIN, OUTPUT);
#endif
}

void ArduinoBoardIndicator::setActive(const bool active)
{
#ifdef ARDUINO_BUILD
    digitalWrite(LED_BUILTIN, active ? HIGH : LOW);
#else
    (void)active;
#endif
}

} // namespace lumalink

#endif