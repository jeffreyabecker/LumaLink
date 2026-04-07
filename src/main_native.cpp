#include "LumaLinkBuild.h"
#include <iostream>

#include "platform/native/NativeRuntimeHost.h"

#if LUMALINK_ENTRY_NATIVE_APP && !defined(PIO_UNIT_TESTING)

int main(int argc, char** argv)
{
    auto options = LumaLink::NativeRuntimeHost::parseOptions(argc, argv);
    if (!options.has_value())
    {
        std::cerr << options.error() << std::endl;
        std::cerr << LumaLink::NativeRuntimeHost::helpText(argc > 0 ? argv[0] : "native_app");
        return static_cast<int>(LumaLink::NativeExitCode::InvalidCli);
    }

    if (options->showHelp)
    {
        std::cout << LumaLink::NativeRuntimeHost::helpText(argc > 0 ? argv[0] : "native_app");
        return static_cast<int>(LumaLink::NativeExitCode::Success);
    }

    LumaLink::NativeRuntimeHost host(std::move(*options));
    const LumaLink::NativeRuntimeReport startupReport = host.start();
    if (startupReport.outcome != LumaLink::NativeRuntimeOutcome::Running &&
        startupReport.outcome != LumaLink::NativeRuntimeOutcome::DegradedButRunning)
    {
        return static_cast<int>(startupReport.exitCode);
    }

    const LumaLink::NativeRuntimeReport shutdownReport = host.run();
    return static_cast<int>(shutdownReport.exitCode);
}

#endif