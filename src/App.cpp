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
    : logger_(currentTimeMs), kernel_(appFilesystem(), logger_)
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

    kernel_.initialize();
    kernel_.configure();

    const DeviceConfig& deviceConfig = StaticDeviceConfig;

    logger_.info(std::string("Device name: ") + deviceConfig.name, std::string("config:device"));
}

void App::loop()
{
    kernel_.run();
}

App app;

} // namespace PicoLED