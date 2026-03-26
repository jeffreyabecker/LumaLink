#pragma once

#include <memory>
#include <ranges>
#include <string_view>

#include "kernel/ConfigurationManager.h"
#include "kernel/EffectManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "kernel/PresetValueStore.h"
#include "kernel/RenderingManager.h"
#include "kernel/Tasks.h"
#include "module/ModuleManager.h"
#include "msgbus/MessageBus.h"
#include "observability/Logger.h"
#include "platform/IFileSystem.h"
#include "render/RenderCommandQueue.h"
#include "render/RenderPipeline.h"

namespace PicoLED
{

class App
{
  public:
    App();
    explicit App(Logger& logger, IFileSystem& filesystem, const char* configPath = "/config");

    [[nodiscard]] bool add(ModuleRegistration registration);
    [[nodiscard]] ModuleManager::ModuleRange modules() const;
    [[nodiscard]] Module* findModule(std::string_view name) const;

    void setUp();
    void loop();

    [[nodiscard]] ConfigurationManager& configurationManager();
    [[nodiscard]] HardwareManager& hardwareManager();
    [[nodiscard]] PaletteCatalogStore& palettes();
    [[nodiscard]] PresetValueStore& presetValueStore();
    [[nodiscard]] EffectManager& effects();
    [[nodiscard]] RenderingManager& renderingManager();
    [[nodiscard]] MessageBus& messageBus();
    [[nodiscard]] Tasks& tasks();
    [[nodiscard]] Logger& logger();

  private:
    [[nodiscard]] ServiceRegistry makeServices() const;

    IFileSystem* filesystem_ = nullptr;
    std::unique_ptr<Logger> ownedLogger_{};
    Logger* logger_ = nullptr;
    ConfigurationManager configurationManager_;
    HardwareManager hardwareManager_;
    PaletteCatalogStore paletteManager_;
    PresetValueStore presetValueStore_;
    EffectManager effectManager_;
    RenderingManager renderingManager_;
    InMemoryRenderCommandQueue renderCommandQueue_{};
    RenderPipeline renderPipeline_;
    MessageBus messageBus_{};
    Tasks tasks_{};
    ModuleManager moduleManager_{};
};

extern App app;

} // namespace PicoLED