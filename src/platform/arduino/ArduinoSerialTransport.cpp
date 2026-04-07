#include "PicoLedBuild.h"

#if LUMALINK_PLATFORM_ARDUINO

#include "platform/arduino/ArduinoSerialTransport.h"

#include <Arduino.h>

#include "platform/arduino/ArduinoByteStreamAdapter.h"

namespace PicoLED
{

std::unique_ptr<IByteChannel> createArduinoSerialByteChannel()
{
    return std::make_unique<ArduinoByteStreamAdapter>(Serial);
}

} // namespace PicoLED

#endif