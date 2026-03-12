#include "App.h"

#include <Arduino.h>

#ifdef NATIVE_BUILD
#include <filesystem>
#else
#include <LittleFS.h>
#endif

#include "config/DeviceConfig.h"
#include "observability/BootLog.h"
#include "util/Time.h"

namespace PicoLED
{

namespace
{

FS& appFilesystem()
{
#ifdef NATIVE_BUILD
    static FS filesystem(std::filesystem::temp_directory_path() / "picoled-native-app");
    return filesystem;
#else
    return LittleFS;
#endif
}

} // namespace

App::App()
    : config_(appFilesystem(), "/config"), hardware_(config_), paletteManager_(config_), renderingManager_(config_),
      moduleManager_(config_), logger_(currentTimeMs),
      kernel_(config_, hardware_, paletteManager_, renderingManager_, moduleManager_, logger_)
{
}

void App::setup()
{
#ifndef NATIVE_BUILD
    Serial.begin(115200);
    installBootLogSink(logger_);

    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, HIGH);
#endif

    if (!kernel_.configure() || !kernel_.setup() || !kernel_.begin())
    {
        logger_.critical("Kernel startup failed", std::string("kernel"));

        return;
    }

    const DeviceConfig deviceConfig = config_.read<DeviceConfig>("device");

    if (!config_.write("device", deviceConfig))
    {
        logger_.error("Failed to write device module config", std::string("config:device"));
    }

    logger_.info(std::string("Device name: ") + deviceConfig.name, std::string("config:device"));
}

void App::loop()
{
    kernel_.loop();

    if (kernel_.isFaulted())
    {
        return;
    }
}

App app;

} // namespace PicoLED