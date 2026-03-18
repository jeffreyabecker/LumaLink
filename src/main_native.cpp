#include "App.h"

#if defined(NATIVE_BUILD) && !defined(PIO_UNIT_TESTING)

#include <iostream>

#include "../lib/native_render_simulator/include/NativeRenderSimulator.h"

int main(int argc, char** argv)
{
    const int simulatorExitCode = PicoLED::NativeRenderSimulator::runCli(argc, argv, std::cout, std::cerr);
    if (simulatorExitCode >= 0)
    {
        return simulatorExitCode;
    }

    PicoLED::app.setup();
    return 0;
}

#endif