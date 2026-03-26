#if defined(ARDUINO_BUILD)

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