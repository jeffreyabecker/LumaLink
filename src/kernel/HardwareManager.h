#pragma once

#include <Arduino.h>

#include "kernel/HardwareManager.Platform.h"

namespace PicoLED
{

    class HardwareManager
    {
    public:
        HardwareManager();
        bool begin();
    };

} // namespace PicoLED
