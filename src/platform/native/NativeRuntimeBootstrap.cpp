#include "PicoLedBuild.h"

#if PICOLED_PLATFORM_NATIVE

#include "platform/RuntimeBootstrap.h"
#include "platform/HttpServerAdvancedCompat.h"

#include <chrono>
#if defined(_WIN32)
#include <httpadv/v1/platform/windows/WindowsFileAdapter.h>
#else
#include <httpadv/v1/platform/posix/PosixFileAdapter.h>
#endif
#include <filesystem>
#include <string>

#include "App.h"
#include "util/Time.h"

namespace
{

uint32_t nativeTimeProvider()
{
    using Clock = std::chrono::steady_clock;
    const auto now = Clock::now();
    static const auto Start = now;
    return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now - Start).count());
}

const std::filesystem::path DefaultDataRoot = std::filesystem::temp_directory_path() / "picoled-native-app";
constexpr const char* DefaultConfigRoot = "/config";
#if defined(_WIN32)
httpadv::v1::platform::windows::WindowsFs DefaultFileSystem(DefaultDataRoot.generic_string());
#else
httpadv::v1::platform::posix::PosixFS DefaultFileSystem(DefaultDataRoot.generic_string());
#endif
PicoLED::Logger DefaultLogger(PicoLED::currentTimeMs);

} // namespace

namespace PicoLED
{

App app(DefaultLogger, DefaultFileSystem, DefaultConfigRoot);

namespace Platform
{

void installTimeProvider()
{
    setTimeProvider(nativeTimeProvider);
}

void prepareAppStartup(Logger& logger)
{
    (void)logger;
    std::error_code errorCode;
    std::filesystem::create_directories(DefaultDataRoot, errorCode);
}

} // namespace Platform

} // namespace PicoLED

#endif