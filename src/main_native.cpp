#include "PicoLedBuild.h"
#include <iostream>

#include "platform/native/NativeRuntimeHost.h"

#if LUMALINK_ENTRY_NATIVE_APP && !defined(PIO_UNIT_TESTING)

int main(int argc, char** argv)
{
    auto options = PicoLED::NativeRuntimeHost::parseOptions(argc, argv);
    if (!options.has_value())
    {
        std::cerr << options.error() << std::endl;
        std::cerr << PicoLED::NativeRuntimeHost::helpText(argc > 0 ? argv[0] : "native_app");
        return static_cast<int>(PicoLED::NativeExitCode::InvalidCli);
    }

    if (options->showHelp)
    {
        std::cout << PicoLED::NativeRuntimeHost::helpText(argc > 0 ? argv[0] : "native_app");
        return static_cast<int>(PicoLED::NativeExitCode::Success);
    }

    PicoLED::NativeRuntimeHost host(std::move(*options));
    const PicoLED::NativeRuntimeReport startupReport = host.start();
    if (startupReport.outcome != PicoLED::NativeRuntimeOutcome::Running &&
        startupReport.outcome != PicoLED::NativeRuntimeOutcome::DegradedButRunning)
    {
        return static_cast<int>(startupReport.exitCode);
    }

    const PicoLED::NativeRuntimeReport shutdownReport = host.run();
    return static_cast<int>(shutdownReport.exitCode);
}

#endif