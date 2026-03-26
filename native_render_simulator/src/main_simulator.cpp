#include "PicoLedBuild.h"
#include "App.h"

#if PICOLED_ENTRY_NATIVE_SIMULATOR && !defined(PIO_UNIT_TESTING)

#include <iostream>

#include "NativeRenderSimulator.h"
#include "platform/RuntimeBootstrap.h"

int main(int argc, char** argv)
{
    PicoLED::Platform::installTimeProvider();

    const int simulatorExitCode = PicoLED::NativeRenderSimulator::runCli(argc, argv, std::cout, std::cerr);
    if (simulatorExitCode >= 0)
    {
        return simulatorExitCode;
    }

    PicoLED::Platform::prepareAppStartup(PicoLED::app.logger());
    PicoLED::app.setUp();
    return 0;
}

#endif