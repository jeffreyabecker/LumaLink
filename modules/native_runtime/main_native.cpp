#include "LumaLinkBuild.h"
#include <iostream>

#include "modules/native_runtime/firmware/NativeRuntime.h"
#include "modules/native_runtime/firmware/NativeRuntimeHost.h"

#if LUMALINK_ENTRY_NATIVE_APP && !defined(PIO_UNIT_TESTING)

int main(int argc, char** argv)
{
    auto options = lumalink::parseOptions(argc, argv);
    if (!options.has_value())
    {
        std::cerr << options.error() << std::endl;
        std::cerr << lumalink::helpText(argc > 0 ? argv[0] : "native_app");
        return static_cast<int>(lumalink::NativeExitCode::InvalidCli);
    }

    if (options->showHelp)
    {
        std::cout << lumalink::helpText(argc > 0 ? argv[0] : "native_app");
        return static_cast<int>(lumalink::NativeExitCode::Success);
    }

    lumalink::NativeRuntimeHost host(std::move(*options));
    const lumalink::NativeRuntimeReport startupReport = host.start();
    if (startupReport.outcome != lumalink::NativeRuntimeOutcome::Running &&
        startupReport.outcome != lumalink::NativeRuntimeOutcome::DegradedButRunning)
    {
        return static_cast<int>(startupReport.exitCode);
    }

    const lumalink::NativeRuntimeReport shutdownReport = host.run();
    return static_cast<int>(shutdownReport.exitCode);
}

#endif