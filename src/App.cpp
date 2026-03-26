#include "App.h"

#include <Arduino.h>

#ifdef NATIVE_BUILD
#include <filesystem>
#include "platform/native/NativeFileSystemAdapter.h"
#else
#include <LittleFS.h>
#include "platform/arduino/ArduinoFileSystemAdapter.h"
#endif

#include "config/DeviceConfig.h"
#include "module/ModuleRegistry.h"
#include "observability/BootLog.h"
#include "util/Time.h"

namespace PicoLED
{

namespace
{

IFileSystem& appFilesystem()
{
#ifdef NATIVE_BUILD
    static NativeFileSystemAdapter fileSystem(std::filesystem::temp_directory_path() / "picoled-native-app");
    return fileSystem;
#else
    static ArduinoFilesystemAdapter fileSystem(LittleFS);
    return fileSystem;
#endif
}

} // namespace

App::App()
    : filesystem_(&appFilesystem()), ownedLogger_(std::make_unique<Logger>(currentTimeMs)), logger_(ownedLogger_.get()),
      configurationManager_(appFilesystem(), "/config"), hardwareManager_(configurationManager_), paletteManager_(),
      presetValueStore_(configurationManager_), effectManager_(), renderingManager_(configurationManager_),
      renderPipeline_(renderCommandQueue_, &effectManager_, &paletteManager_), moduleManager_()
{
    renderingManager_.bindEffectManager(effectManager_);
    renderingManager_.bindRenderCommandQueue(renderCommandQueue_);
}

App::App(Logger& logger, IFileSystem& filesystem, const char* configPath)
    : filesystem_(&filesystem), logger_(&logger), configurationManager_(filesystem, configPath),
      hardwareManager_(configurationManager_), paletteManager_(), presetValueStore_(configurationManager_),
      effectManager_(), renderingManager_(configurationManager_),
      renderPipeline_(renderCommandQueue_, &effectManager_, &paletteManager_), moduleManager_()
{
    renderingManager_.bindEffectManager(effectManager_);
    renderingManager_.bindRenderCommandQueue(renderCommandQueue_);
}

bool App::add(ModuleRegistration registration)
{
    return moduleManager_.add(std::move(registration));
}

ModuleManager::ModuleRange App::modules() const
{
    return moduleManager_.modules();
}

Module* App::findModule(const std::string_view name) const
{
    return moduleManager_.findModule(name);
}

void App::setUp()
{
#ifndef NATIVE_BUILD
    Serial.begin(115200);
    installBootLogSink(*logger_);

    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, HIGH);
#endif

    (void)initializeModules(moduleManager_);

    ServiceRegistry services = makeServices();
    (void)moduleManager_.initialize(services);

    (void)configurationManager_.begin();
    (void)hardwareManager_.begin();
    (void)paletteManager_.begin();
    (void)presetValueStore_.begin();
    (void)renderingManager_.begin();

    services = makeServices();
    (void)moduleManager_.configure(services);

    const DeviceConfig& deviceConfig = StaticDeviceConfig;

    if (logger_ != nullptr)
    {
        logger_->info(std::string("Device name: ") + deviceConfig.name, std::string("config:device"));
    }
}

void App::loop()
{
    moduleManager_.run();
    (void)tasks_.startAll();
    (void)renderPipeline_.loop();
}

ConfigurationManager& App::configurationManager()
{
    return configurationManager_;
}

HardwareManager& App::hardwareManager()
{
    return hardwareManager_;
}

PaletteCatalogStore& App::palettes()
{
    return paletteManager_;
}

PresetValueStore& App::presetValueStore()
{
    return presetValueStore_;
}

EffectManager& App::effects()
{
    return effectManager_;
}

RenderingManager& App::renderingManager()
{
    return renderingManager_;
}

MessageBus& App::messageBus()
{
    return messageBus_;
}

Tasks& App::tasks()
{
    return tasks_;
}

Logger& App::logger()
{
    return *logger_;
}

ServiceRegistry App::makeServices() const
{
    ServiceRegistry services;
    services.set(ServiceRegistry::EffectManagerServiceTag, const_cast<EffectManager*>(&effectManager_));
    services.set(ServiceRegistry::PaletteCatalogStoreServiceTag, const_cast<PaletteCatalogStore*>(&paletteManager_));
    services.set(ServiceRegistry::PresetValueStoreServiceTag, const_cast<PresetValueStore*>(&presetValueStore_));
    services.set(ServiceRegistry::RenderingManagerServiceTag, const_cast<RenderingManager*>(&renderingManager_));
    services.set(ServiceRegistry::TasksServiceTag, const_cast<Tasks*>(&tasks_));
    services.set(ServiceRegistry::LoggerServiceTag, logger_);
    services.set(ServiceRegistry::MessageBusServiceTag, const_cast<MessageBus*>(&messageBus_));
    return services;
}

App app;

} // namespace PicoLED