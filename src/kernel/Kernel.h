#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "control/CommandBus.h"
#include "control/ControlCatalogProvider.h"
#include "control/ControlDispatcher.h"
#include "control/QueryBus.h"
#include "control/services/SystemControlService.h"
#include "render/PaletteDefinitions.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectCatalogQuery.h"
#include "kernel/EffectManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "kernel/RenderingManager.h"
#include "module/ModuleCatalogQuery.h"
#include "module/ModuleManager.h"
#include "render/RuntimePaletteTypes.h"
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

enum class KernelTaskCore : int8_t
{
    Any = -1,
    Core0 = 0,
    Core1 = 1,
};

struct KernelTaskRegistration
{
    std::string name;
    std::string owner;
    uint32_t stackSizeWords = 2048;
    uint32_t priority = 1;
    KernelTaskCore coreAffinity = KernelTaskCore::Any;
    void (*entryPoint)(void*) = nullptr;
    void* context = nullptr;
    bool started = false;
    void* nativeHandle = nullptr;
};

class Kernel
{
  public:
    Kernel(ConfigurationManager& configurationManager, HardwareManager& hardwareManager,
           PaletteCatalogStore& paletteManager, RenderingManager& renderingManager, ModuleManager& moduleManager,
           Logger& logger);
    Kernel(ConfigurationManager& configurationManager, HardwareManager& hardwareManager,
           PaletteCatalogStore& paletteManager, ModuleManager& moduleManager, Logger& logger);

    bool configure();
    bool setup();
    bool begin();
    void loop();

    [[nodiscard]] KernelPhase phase() const;
    [[nodiscard]] std::span<const StartupIssue> startupIssues() const;
    [[nodiscard]] bool isDegraded() const;
    [[nodiscard]] bool isFaulted() const;
    [[nodiscard]] bool registerTask(KernelTaskRegistration task);
    [[nodiscard]] std::span<const KernelTaskRegistration> tasks() const;
    [[nodiscard]] bool hasTask(std::string_view name) const;
    [[nodiscard]] bool isTaskStarted(std::string_view name) const;
    [[nodiscard]] CommandBus& commands();
    [[nodiscard]] const CommandBus& commands() const;
    [[nodiscard]] QueryBus& queries();
    [[nodiscard]] const QueryBus& queries() const;
    [[nodiscard]] ControlCatalogProvider& controlCatalog();
    [[nodiscard]] const ControlCatalogProvider& controlCatalog() const;
    [[nodiscard]] ControlDispatcher& controlDispatcher();
    [[nodiscard]] const ControlDispatcher& controlDispatcher() const;
    [[nodiscard]] Logger& logger();
    [[nodiscard]] const Logger& logger() const;
    [[nodiscard]] bool registerModulePalette(std::string_view sourceModule, std::string paletteId,
                                             std::string displayName,
                                             std::vector<Render::EffectParameterDescriptor> parameters,
                                             RuntimePaletteFactory factory);
    [[nodiscard]] PaletteCatalogStore& palettes();
    [[nodiscard]] const PaletteCatalogStore& palettes() const;
    [[nodiscard]] EffectManager& effects();
    [[nodiscard]] const EffectManager& effects() const;
    [[nodiscard]] ModuleManager& modules();
    [[nodiscard]] const ModuleManager& modules() const;

  private:
    static constexpr std::size_t MaxStartupIssues = 8;

    [[nodiscard]] bool registerBaselineContracts();
    [[nodiscard]] bool registerBuiltInModules();
    [[nodiscard]] bool startRegisteredTasks();
    [[nodiscard]] bool applyPendingModulePalettes();
    [[nodiscard]] KernelTaskRegistration* findTask(std::string_view name);
    [[nodiscard]] const KernelTaskRegistration* findTask(std::string_view name) const;
    bool unregisterTasksByOwner(std::string_view owner);
    void discardPendingModulePalettes(std::string_view sourceModule);
    [[nodiscard]] bool handleInvalidTransition(KernelPhase expectedPhase, std::string_view attemptedAction);
    [[nodiscard]] bool handleModuleFailure(const class Module& module, std::string_view code, std::string_view message);
    [[nodiscard]] bool transitionTo(KernelPhase nextPhase);
    void logCommandExecution(std::string_view typeKey, const CommandContext& context, const CommandResult& result);
    void addIssue(std::string_view subsystem, std::string_view code, std::string_view message, bool isCritical);

    std::unique_ptr<RenderingManager> ownedRenderingManager_{};
    std::unique_ptr<EffectManager> ownedEffectManager_{};
    std::unique_ptr<InMemoryRenderCommandQueue> ownedRenderCommandQueue_{};
    std::unique_ptr<RenderPipeline> ownedRenderPipeline_{};
    ConfigurationManager& configurationManager_;
    HardwareManager& hardwareManager_;
    PaletteCatalogStore& paletteManager_;
    EffectManager& effectManager_;
    RenderingManager& renderingManager_;
    ModuleManager& moduleManager_;
    Logger& logger_;
    CommandBus commandBus_{};
    QueryBus queryBus_{};
    ControlCatalogProvider controlCatalogProvider_{};
    ControlDispatcher controlDispatcher_{};
    ControlCatalogQueryHandler controlCatalogQueryHandler_{};
    SystemControlService systemControlService_{};
    RebootCommandHandler rebootCommandHandler_{};
    TurnOffLightsCommandHandler turnOffLightsCommandHandler_{};
    GetSystemStateQueryHandler getSystemStateQueryHandler_{};
    ModuleCatalogQueryHandler moduleCatalogQueryHandler_{};
    EffectCatalogQueryHandler effectCatalogQueryHandler_{};
    bool baselineContractsRegistered_ = false;
    KernelPhase phase_ = KernelPhase::Constructed;
    std::array<StartupIssue, MaxStartupIssues> startupIssues_{};
    std::size_t startupIssueCount_ = 0;
    bool degradedStartup_ = false;
    bool tasksStarted_ = false;

    struct ModulePaletteContribution
    {
        std::string sourceModule;
        std::string paletteId;
        std::string displayName;
        std::vector<Render::EffectParameterDescriptor> parameters;
        RuntimePaletteFactory factory;
    };

    std::vector<ModulePaletteContribution> pendingModulePalettes_{};
    std::vector<KernelTaskRegistration> tasks_{};
    std::vector<std::unique_ptr<Module>> builtInModules_{};
};

} // namespace PicoLED