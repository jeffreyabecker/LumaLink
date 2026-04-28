#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include "NativeRuntime.h"
#include "LumaLinkConfig.h"

#include <array>
#include <charconv>
#include <cstdlib>
#include <sstream>
#include <system_error>

namespace
{

constexpr uint16_t DefaultHttpListenPort = 80;

std::filesystem::path defaultDataRoot()
{
#if defined(_WIN32)
    const char* localAppData = std::getenv("LOCALAPPDATA");
    const std::string base = (localAppData && *localAppData) ? localAppData : "C:/Users/Default/AppData/Local";
    return std::filesystem::path(base) / AppRuntimeDataDir;
#else
    const char* home = std::getenv("HOME");
    const std::filesystem::path base = (home && *home) ? home : std::filesystem::current_path();
    return base / AppRuntimeDataDir;
#endif
}

} // namespace

namespace lumalink
{

std::expected<NativeAppOptions, std::string> parseOptions(int argc, char** argv)
{
    NativeAppOptions options;
    bool dataRootProvided = false;

    for (int index = 1; index < argc; ++index)
    {
        const std::string_view argument = argv[index];
        if (argument == "--help")
        {
            options.showHelp = true;
            continue;
        }

        if (argument == "--data-root")
        {
            if ((index + 1) >= argc)
            {
                return std::unexpected("Missing value for --data-root");
            }

            options.dataRoot = argv[++index];
            dataRootProvided = true;
            continue;
        }

        if (argument == "--http-port")
        {
            if ((index + 1) >= argc)
            {
                return std::unexpected("Missing value for --http-port");
            }

            const std::string_view value = argv[++index];
            uint32_t parsedPort = 0;
            const auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), parsedPort);
            if (ec != std::errc{} || ptr != (value.data() + value.size()) || parsedPort == 0 || parsedPort > 65535)
            {
                return std::unexpected("Unsupported value for --http-port: " + std::string(value));
            }

            options.httpListenPort = static_cast<uint16_t>(parsedPort);
            continue;
        }

        return std::unexpected("Unknown argument: " + std::string(argument));
    }

    if (!dataRootProvided)
    {
        options.dataRoot = defaultDataRoot();
    }

    return options;
}

std::string helpText(const char* programName)
{
    std::ostringstream stream;
    stream << "Usage: " << (programName == nullptr ? "native_app" : programName)
           << " [--data-root <path>] [--http-port <1-65535>] [--help]\n";
    stream << "  --data-root  Root directory for config, logs, cache, runtime data, and web assets\n";
    stream << "               If omitted: defaults to %LOCALAPPDATA%/" << AppRuntimeDataDir << " on Windows or ~/"
           << AppRuntimeDataDir << " on macOS/Linux.\n";
    stream << "  --http-port  HTTP listen port for the hosted control surface. Default: " << DefaultHttpListenPort
           << "\n";
    stream << "  --help       Print this usage text and exit\n";
    return stream.str();
}

} // namespace lumalink

#endif