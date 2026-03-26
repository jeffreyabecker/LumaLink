#include "App.h"
#include "platform/RuntimeBootstrap.h"

#if defined(ARDUINO_BUILD)

static void setUp()
{
    PicoLED::Platform::installTimeProvider();
    PicoLED::Platform::prepareAppStartup(PicoLED::app.logger());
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
