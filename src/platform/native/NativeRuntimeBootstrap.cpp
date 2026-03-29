#include "PicoLedBuild.h"

#if PICOLED_PLATFORM_NATIVE

#include "platform/RuntimeBootstrap.h"

#include <chrono>
#include <compat/platform/NativeFileAdapter.h>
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
HttpServerAdvanced::Compat::platform::NativeFS DefaultFileSystem(DefaultDataRoot.generic_string());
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