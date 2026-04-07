#include "LumaLinkBuild.h"
#include "App.h"
#include "platform/RuntimeBootstrap.h"

#if LUMALINK_ENTRY_ARDUINO

static void setUp()
{
    LumaLink::Platform::installTimeProvider();
    LumaLink::Platform::prepareAppStartup(LumaLink::app.logger());
    LumaLink::app.setUp();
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
        LumaLink::app.loop();
        delay(1);
    }
}

#endif
