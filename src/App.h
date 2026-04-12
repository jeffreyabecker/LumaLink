#pragma once

#include <memory>
#include <optional>
#include <ranges>
#include <string_view>

#include "LumaLinkBuild.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/DebugOnlyOutput.h"
#include "kernel/HardwareManager.h"
#include "kernel/IFindEffectRegistrations.h"
#include "kernel/ICreatePalettes.h"
#include "kernel/RenderingManager.h"
#include "modules/effects_core/firmware/scenes/SceneApplicationService.h"
#include "modules/effects_core/firmware/scenes/SceneManager.h"
#include "kernel/SystemControlService.h"
#include "kernel/Tasks.h"
#include "module/ModuleManager.h"
#include "modules/effects_core/firmware/EffectManager.h"
#include "modules/effects_core/firmware/PaletteCatalogStore.h"
#include "observability/Logger.h"
#include "modules/presets/firmware/PresetValueStore.h"
#include <LumaLinkPlatform.h>
#include "platform/IRuntimeServices.h"
#include "render/OutputFactory.h"
#include "render/RenderCommandQueue.h"
#include "render/RenderPipeline.h"

namespace lumalink
{

class EffectManager;
class PaletteCatalogStore;

struct AppDependencies
{
    Logger& logger;
    ServiceRegistry& services;
    const char* configPath = "/config";
};

class App
{
  public:
    explicit App(const AppDependencies& dependencies);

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
    bool registerKernelOutputTypes();
    void refreshServices(ServiceRegistry& services) const;
    void shutdownModules();

    Logger* logger_ = nullptr;
    ServiceRegistry* services_ = nullptr;
    lumalink::platform::filesystem::IFileSystem* filesystem_ = nullptr;
    IRuntimeServices* runtimeServices_ = nullptr;
    IRuntimeControlSurface* runtimeControl_ = nullptr;
    uint16_t httpListenPort_ = 80;
    ConfigurationManager configurationManager_;
    HardwareManager hardwareManager_;
    SceneManager sceneManager_;
    PresetValueStore presetValueStore_;
    DefaultPaletteCreator paletteCreator_{};
    DefaultEffectRegistrationProvider effectRegistrationProvider_{};
    RenderingManager renderingManager_;
    SceneApplicationService sceneApplicationService_;
    SystemControlService systemControlService_;
    std::unique_ptr<IRenderCommandQueue> renderCommandQueue_{};
    OutputFactory outputFactory_;
    DebugOnlyOutputTypeDescriptor debugOnlyOutputTypeDescriptor_{};
    std::optional<RenderPipeline> renderPipeline_{};
    Tasks tasks_{};
    ModuleManager moduleManager_{};
    bool started_ = false;
    bool modulesStarted_ = false;
    bool modulesShutdown_ = false;
};

extern App app;

} // namespace lumalink