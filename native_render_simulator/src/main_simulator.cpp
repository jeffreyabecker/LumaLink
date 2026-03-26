#include "App.h"

#if defined(NATIVE_BUILD) && defined(NATIVE_SIMULATOR) && !defined(PIO_UNIT_TESTING)

#include <iostream>

#include "NativeRenderSimulator.h"

int main(int argc, char** argv)
{
    const int simulatorExitCode = PicoLED::NativeRenderSimulator::runCli(argc, argv, std::cout, std::cerr);
    if (simulatorExitCode >= 0)
    {
        return simulatorExitCode;
    }

    PicoLED::app.setUp();
    return 0;
}

#endif