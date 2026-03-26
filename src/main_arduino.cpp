#include "App.h"

#if defined(ARDUINO_BUILD)

static void setUp()
{
    PicoLED::app.setUp();
}

// Provide Arduino-compatible `setup()` symbol expected by the core/linker.
extern "C" void setup()
{
    setUp();
}

void loop()
{
    while (true)
    {
        PicoLED::app.loop();
    }
}

#endif
