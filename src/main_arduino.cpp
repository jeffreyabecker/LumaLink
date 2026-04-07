#include "LumaLinkBuild.h"
#include "App.h"
#include "platform/RuntimeBootstrap.h"

#if LUMALINK_ENTRY_ARDUINO

static void setUp()
{
    lumalink::platform_bootstrap::installTimeProvider();
    lumalink::platform_bootstrap::prepareAppStartup(lumalink::app.logger());
    lumalink::app.setUp();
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
        lumalink::app.loop();
        delay(1);
    }
}

#endif
