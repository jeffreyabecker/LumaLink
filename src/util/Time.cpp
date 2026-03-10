#include "util/Time.h"

#include <Arduino.h>

namespace PicoLED
{

uint32_t currentTimeMs()
{
    return static_cast<uint32_t>(millis());
}

} // namespace PicoLED