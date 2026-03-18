#pragma once

#include <array>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "msgbus/MessageBus.h"
#include "render/PaletteDefinitions.h"
#include "kernel/ConfigurationManager.h"

#include "kernel/EffectManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "kernel/PresetValueStore.h"
#include "kernel/RenderingManager.h"
#include "kernel/Tasks.h"

#include "module/ModuleManager.h"
#include "render/RenderCommandQueue.h"
#include "render/RenderPipeline.h"

namespace PicoLED
{

class Logger;

enum class KernelPhase : uint8_t
{
    Constructed,
    Configuring,
    SettingUp,
    Starting,
    Running,
    Degraded,
    Faulted,
};

struct StartupIssue
{
    std::string_view subsystem;
    std::string_view code;
    std::string_view message;
    bool isCritical;
};

class Kernel
{
  public:
    Kernel(ConfigurationManager& configurationManager, HardwareManager& hardwareManager,
           PaletteCatalogStore& paletteManager, PresetValueStore& presetValueStore, RenderingManager& renderingManager,
           ModuleManager& moduleManager, Logger& logger);
    Kernel(ConfigurationManager& configurationManager, HardwareManager& hardwareManager,
           PaletteCatalogStore& paletteManager, ModuleManager& moduleManager, Logger& logger);

    bool configure();
    bool setup();
    bool begin();
    void loop();

    [[nodiscard]] KernelPhase phase() const;
    [[nodiscard]] std::span<const StartupIssue> startupIssues() const;
        [[nodiscard]] Tasks& tasks();
    [[nodiscard]] MessageBus& messageBus();

    [[nodiscard]] Logger& logger();
    [[nodiscard]] PaletteCatalogStore& palettes();
    [[nodiscard]] EffectManager& effects();
    [[nodiscard]] ModuleManager& modules();

  private:
    static constexpr std::size_t MaxStartupIssues = 8;

    [[nodiscard]] bool registerBaselineMessages();
    [[nodiscard]] bool registerBuiltInModules();
    [[nodiscard]] bool hasFailedModule(std::string_view name) const;
    [[nodiscard]] bool handleInvalidTransition(KernelPhase expectedPhase, std::string_view attemptedAction);
    [[nodiscard]] bool handleModuleFailure(const class Module& module, std::string_view code, std::string_view message);
    [[nodiscard]] bool transitionTo(KernelPhase nextPhase);

    void addIssue(std::string_view subsystem, std::string_view code, std::string_view message, bool isCritical);

    std::unique_ptr<RenderingManager> ownedRenderingManager_{};
    std::unique_ptr<EffectManager> ownedEffectManager_{};
    std::unique_ptr<PresetValueStore> ownedPresetValueStore_{};
    std::unique_ptr<InMemoryRenderCommandQueue> ownedRenderCommandQueue_{};
    std::unique_ptr<RenderPipeline> ownedRenderPipeline_{};
    ConfigurationManager& configurationManager_;
    HardwareManager& hardwareManager_;
    PaletteCatalogStore& paletteManager_;
    PresetValueStore& presetValueStore_;
    EffectManager& effectManager_;
    RenderingManager& renderingManager_;
    ModuleManager& moduleManager_;
    Logger& logger_;
    MessageBus messageBus_{};

    bool baselineMessagesRegistered_ = false;
    KernelPhase phase_ = KernelPhase::Constructed;
    std::array<StartupIssue, MaxStartupIssues> startupIssues_{};
    std::size_t startupIssueCount_ = 0;
    bool degradedStartup_ = false;
    std::vector<std::string> failedModules_{};
    Tasks tasks_{};
    std::vector<std::unique_ptr<Module>> builtInModules_{};
};

} // namespace PicoLED