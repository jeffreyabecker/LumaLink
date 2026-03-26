#include "PicoLedBuild.h"
#include "App.h"
#include "platform/RuntimeBootstrap.h"

#if PICOLED_ENTRY_NATIVE_APP && !defined(PIO_UNIT_TESTING)

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    PicoLED::Platform::installTimeProvider();
    PicoLED::Platform::prepareAppStartup(PicoLED::app.logger());
    PicoLED::app.setUp();
    return 0;
}

#endif