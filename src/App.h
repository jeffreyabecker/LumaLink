#pragma once

#include <ranges>
#include <string_view>

#include "LumaLinkBuild.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "kernel/RenderingManager.h"
#include "kernel/SceneApplicationService.h"
#include "kernel/SceneManager.h"
#include "kernel/SystemControlService.h"
#include "kernel/Tasks.h"
#include "module/ModuleManager.h"
#include "observability/Logger.h"
#include "modules/presets/firmware/PresetValueStore.h"
#include <LumaLinkPlatform.h>
#include "platform/IRuntimeControlSurface.h"
#include "render/OutputFactory.h"
#include "render/RenderCommandQueue.h"
#include "render/RenderPipeline.h"

#if LUMALINK_PLATFORM_ARDUINO
#include "platform/arduino/FreeRTOSRenderCommandQueue.h"
#elif LUMALINK_PLATFORM_NATIVE
#include "platform/native/LockedRenderCommandQueue.h"
#endif

namespace lumalink
{

struct AppDependencies
{
    Logger& logger;
    lumalink::platform::filesystem::IFileSystem& filesystem;
    const char* configPath = "/config";
    ITaskRuntime* taskRuntime = nullptr;
    IRuntimeControlSurface* runtimeControl = nullptr;
    uint16_t httpListenPort = 80;
};

class App
{
  public:
    explicit App(const AppDependencies& dependencies);
        explicit App(Logger& logger, lumalink::platform::filesystem::IFileSystem& filesystem,
                                 const char* configPath = "/config");

     bool add(ModuleRegistration registration);
     ModuleManager::ModuleRange modules() const;
     Module* findModule(std::string_view name) const;

    void setUp();
     bool start();
    void requestStop();
    void join();
    void loop();

     ConfigurationManager& configurationManager();
     HardwareManager& hardwareManager();
     PaletteCatalogStore& palettes();
     SceneManager& scenes();
     PresetValueStore& presetValueStore();
     EffectManager& effects();
     RenderingManager& renderingManager();
     SceneApplicationService& sceneApplicationService();
     SystemControlService& systemControlService();
     OutputFactory& outputFactory();
     RenderPipeline& renderPipeline();
     Tasks& tasks();
     Logger& logger();

  private:
    void runRenderIteration();
     bool ensureRenderTaskRegistered();
    void refreshServices(ServiceRegistry& services) const;
    void shutdownModules();

    Logger* logger_ = nullptr;
    lumalink::platform::filesystem::IFileSystem* filesystem_ = nullptr;
    IRuntimeControlSurface* runtimeControl_ = nullptr;
    uint16_t httpListenPort_ = 80;
    ConfigurationManager configurationManager_;
    HardwareManager hardwareManager_;
    PaletteCatalogStore paletteManager_;
    SceneManager sceneManager_;
    PresetValueStore presetValueStore_;
    EffectManager effectManager_;
    RenderingManager renderingManager_;
    SceneApplicationService sceneApplicationService_;
    SystemControlService systemControlService_;
    LockedRenderCommandQueue renderCommandQueue_{};
    OutputFactory outputFactory_;
    RenderPipeline renderPipeline_;
    Tasks tasks_{};
    ServiceRegistry services_{};
    ModuleManager moduleManager_{};
    bool started_ = false;
    bool modulesStarted_ = false;
    bool modulesShutdown_ = false;
};

extern App app;

} // namespace lumalink