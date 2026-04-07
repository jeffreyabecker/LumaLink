#include "PicoLedBuild.h"
#include "App.h"
#include "platform/RuntimeBootstrap.h"

#if LUMALINK_ENTRY_ARDUINO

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
        delay(1);
    }
}

#endif
