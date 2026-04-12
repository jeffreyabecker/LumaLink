#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include "platform/RuntimeBootstrap.h"
#include <LumaLinkPlatform.h>

#include <chrono>
#if defined(_WIN32)
#include <lumalink/platform/windows/WindowsFileAdapter.h>
#else
#include <lumalink/platform/posix/PosixFileAdapter.h>
#endif
#include <filesystem>
#include <string>

#include "App.h"

namespace
{

const std::filesystem::path DefaultDataRoot = std::filesystem::temp_directory_path() / "lumalink-native-app";
constexpr const char* DefaultConfigRoot = "/config";
#if defined(_WIN32)
lumalink::platform::windows::WindowsFs DefaultFileSystem(DefaultDataRoot.generic_string());
#else
lumalink::platform::posix::PosixFS DefaultFileSystem(DefaultDataRoot.generic_string());
#endif
lumalink::platform::MonotonicClock DefaultMonotonicClock;
lumalink::Logger DefaultLogger([]() { return static_cast<uint32_t>(DefaultMonotonicClock.monotonicNow().value); });

} // namespace

namespace lumalink
{

App app(DefaultLogger, DefaultFileSystem, DefaultConfigRoot);

namespace platform_bootstrap
{

void prepareAppStartup(Logger& logger)
{
    (void)logger;
    std::error_code errorCode;
    std::filesystem::create_directories(DefaultDataRoot, errorCode);
}

} // namespace platform_bootstrap

} // namespace lumalink

#endif