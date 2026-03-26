#if defined(NATIVE_BUILD)

#include "platform/RuntimeBootstrap.h"

#include <chrono>
#include <filesystem>

#include "App.h"
#include "platform/native/NativeFileSystemAdapter.h"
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

PicoLED::NativeFileSystemAdapter DefaultFileSystem(std::filesystem::temp_directory_path() / "picoled-native-app");
PicoLED::Logger DefaultLogger(PicoLED::currentTimeMs);

} // namespace

namespace PicoLED
{

App app(DefaultLogger, DefaultFileSystem, "/config");

namespace Platform
{

void installTimeProvider()
{
    setTimeProvider(nativeTimeProvider);
}

void prepareAppStartup(Logger& logger)
{
    (void)logger;
}

} // namespace Platform

} // namespace PicoLED

#endif