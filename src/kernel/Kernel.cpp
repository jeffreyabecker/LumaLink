#include "kernel/Kernel.h"

#include <algorithm>

#ifndef NATIVE_BUILD
#include "util/FreeRTOS.h"
#include <task.h>
#endif

#include "control/ControlCatalogProvider.h"
#include "control/contracts/catalog/ControlCatalogContracts.h"
#include "control/contracts/effects/EffectControlContracts.h"
#include "module/Module.h"
#include "module/ModuleCatalogContracts.h"
#include "module/ModuleRegistry.h"
#include "observability/Logger.h"
#include "util/Time.h"

namespace PicoLED
{

namespace
{

constexpr std::string_view KernelSubsystem = "kernel";
constexpr std::string_view ConfigSubsystem = "config";
constexpr std::string_view HardwareSubsystem = "hardware";
constexpr std::string_view EffectSubsystem = "effect";
constexpr std::string_view PaletteSubsystem = "palette";
constexpr std::string_view RenderingSubsystem = "rendering";

constexpr std::string_view KernelInvalidPhaseTransition = "KERNEL_INVALID_PHASE_TRANSITION";
constexpr std::string_view ConfigLoadFailed = "CFG_LOAD_FAILED";
constexpr std::string_view ServiceNotReady = "SERVICE_NOT_READY";
constexpr std::string_view HardwareSetupFailed = "HARDWARE_SETUP_FAILED";
constexpr std::string_view EffectSetupFailed = "EFFECT_SETUP_FAILED";
constexpr std::string_view PaletteSetupFailed = "PALETTE_SETUP_FAILED";
constexpr std::string_view RenderingSetupFailed = "RENDERING_SETUP_FAILED";
constexpr std::string_view ModuleManagerInitFailed = "MODULE_MANAGER_INIT_FAILED";
constexpr std::string_view ModuleConfigureFailed = "MODULE_CONFIGURE_FAILED";
constexpr std::string_view ModuleSetupFailed = "MODULE_SETUP_FAILED";
constexpr std::string_view ModuleCommandRegistrationFailed = "MODULE_COMMAND_REGISTRATION_FAILED";
constexpr std::string_view ModuleQueryRegistrationFailed = "MODULE_QUERY_REGISTRATION_FAILED";
constexpr std::string_view ModuleBeginFailed = "MODULE_BEGIN_FAILED";
constexpr std::string_view KernelCommandRegistrationFailed = "KERNEL_COMMAND_REGISTRATION_FAILED";
constexpr std::string_view KernelQueryRegistrationFailed = "KERNEL_QUERY_REGISTRATION_FAILED";
constexpr std::string_view KernelTaskStartFailed = "KERNEL_TASK_START_FAILED";

[[nodiscard]] bool isValidTaskCoreAffinity(const KernelTaskCore coreAffinity)
{
    switch (coreAffinity)
    {
        case KernelTaskCore::Any:
        case KernelTaskCore::Core0:
        case KernelTaskCore::Core1:
            return true;
    }

    return false;
}

#ifndef NATIVE_BUILD
[[nodiscard]] BaseType_t startKernelTask(KernelTaskRegistration& task)
{
    TaskHandle_t handle = nullptr;

#if (configNUMBER_OF_CORES > 1) && (configUSE_CORE_AFFINITY == 1)
    UBaseType_t coreAffinityMask = tskNO_AFFINITY;
    if (task.coreAffinity == KernelTaskCore::Core0)
    {
        coreAffinityMask = static_cast<UBaseType_t>(1U << 0);
    }
    else if (task.coreAffinity == KernelTaskCore::Core1)
    {
        coreAffinityMask = static_cast<UBaseType_t>(1U << 1);
    }

    const BaseType_t result = xTaskCreateAffinitySet(task.entryPoint, task.name.c_str(), task.stackSizeWords,
                                                     task.context, task.priority, coreAffinityMask, &handle);
#else
    const BaseType_t result =
        xTaskCreate(task.entryPoint, task.name.c_str(), task.stackSizeWords, task.context, task.priority, &handle);
#endif

    if (result != pdPASS)
    {
        return result;
    }

    task.started = true;
    task.nativeHandle = handle;
    return result;
}
#endif

[[nodiscard]] const char* controlSourceName(ControlSource source)
{
    switch (source)
    {
        case ControlSource::Http:
            return "http";
        case ControlSource::Serial:
            return "serial";
        case ControlSource::Ddp:
            return "ddp";
        case ControlSource::Module:
            return "module";
    }

    return "module";
}

[[nodiscard]] bool isPaletteRegistrationPhase(const KernelPhase phase)
{
    return phase == KernelPhase::SettingUp || phase == KernelPhase::Starting;
}

[[nodiscard]] bool validateModulePaletteDefinition(const std::string_view paletteId, const std::string_view displayName,
                                                   const std::vector<Render::EffectParameterDescriptor>& parameters,
                                                   const RuntimePaletteFactory& factory)
{
    if (paletteId.empty() || displayName.empty() || !factory)
    {
        return false;
    }

    for (const Render::EffectParameterDescriptor& parameter : parameters)
    {
        if (!parameter.isValid())
        {
            return false;
        }
    }

    return factory() != nullptr;
}

} // namespace

Kernel::Kernel(ConfigurationManager& configurationManager, HardwareManager& hardwareManager,
               PaletteCatalogStore& paletteManager, RenderingManager& renderingManager, ModuleManager& moduleManager,
               Logger& logger)
    : ownedEffectManager_(std::make_unique<EffectManager>(configurationManager)),
      configurationManager_(configurationManager), hardwareManager_(hardwareManager), paletteManager_(paletteManager),
      effectManager_(*ownedEffectManager_), renderingManager_(renderingManager), moduleManager_(moduleManager),
      logger_(logger)
{
    renderingManager_.bindEffectManager(effectManager_);
    ownedRenderCommandQueue_ = std::make_unique<InMemoryRenderCommandQueue>();
    renderingManager_.bindRenderCommandQueue(*ownedRenderCommandQueue_);
    ownedRenderPipeline_ =
        std::make_unique<RenderPipeline>(*ownedRenderCommandQueue_, &effectManager_, &paletteManager_);
    controlDispatcher_.bind(commandBus_, queryBus_, controlCatalogProvider_);
    commandBus_.setExecutionObserver(
        [this](std::string_view typeKey, const CommandContext& context, const CommandResult& result)
        { logCommandExecution(typeKey, context, result); });
}

Kernel::Kernel(ConfigurationManager& configurationManager, HardwareManager& hardwareManager,
               PaletteCatalogStore& paletteManager, ModuleManager& moduleManager, Logger& logger)
    : ownedRenderingManager_(std::make_unique<RenderingManager>(configurationManager)),
      ownedEffectManager_(std::make_unique<EffectManager>(configurationManager)),
      configurationManager_(configurationManager), hardwareManager_(hardwareManager), paletteManager_(paletteManager),
      effectManager_(*ownedEffectManager_), renderingManager_(*ownedRenderingManager_), moduleManager_(moduleManager),
      logger_(logger)
{
    renderingManager_.bindEffectManager(effectManager_);
    ownedRenderCommandQueue_ = std::make_unique<InMemoryRenderCommandQueue>();
    renderingManager_.bindRenderCommandQueue(*ownedRenderCommandQueue_);
    ownedRenderPipeline_ =
        std::make_unique<RenderPipeline>(*ownedRenderCommandQueue_, &effectManager_, &paletteManager_);
    controlDispatcher_.bind(commandBus_, queryBus_, controlCatalogProvider_);
    commandBus_.setExecutionObserver(
        [this](std::string_view typeKey, const CommandContext& context, const CommandResult& result)
        { logCommandExecution(typeKey, context, result); });
}

bool Kernel::configure()
{
    if (phase_ == KernelPhase::Configuring)
    {
        return true;
    }

    if (phase_ != KernelPhase::Constructed)
    {
        return handleInvalidTransition(KernelPhase::Constructed, "configure");
    }

    if (!transitionTo(KernelPhase::Configuring))
    {
        return false;
    }

    if (!configurationManager_.begin())
    {
        addIssue(ConfigSubsystem, ConfigLoadFailed, "Configuration manager failed to initialize", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!registerBaselineContracts())
    {
        return false;
    }

    return true;
}

bool Kernel::setup()
{
    if (phase_ == KernelPhase::SettingUp)
    {
        return true;
    }

    if (phase_ != KernelPhase::Configuring)
    {
        return handleInvalidTransition(KernelPhase::Configuring, "setup");
    }

    if (!configurationManager_.ready())
    {
        addIssue(KernelSubsystem, ServiceNotReady, "Configuration manager must be ready before setup", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!transitionTo(KernelPhase::SettingUp))
    {
        return false;
    }

    if (!hardwareManager_.begin())
    {
        addIssue(HardwareSubsystem, HardwareSetupFailed, "Hardware manager failed to initialize", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!effectManager_.begin())
    {
        addIssue(EffectSubsystem, EffectSetupFailed, "Effect manager failed to initialize", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!paletteManager_.begin())
    {
        addIssue(PaletteSubsystem, PaletteSetupFailed, "Palette manager failed to initialize", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!renderingManager_.begin())
    {
        addIssue(RenderingSubsystem, RenderingSetupFailed, "Rendering manager failed to initialize", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!registerBuiltInModules())
    {
        addIssue(KernelSubsystem, ModuleManagerInitFailed, "Failed to register built-in modules", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!moduleManager_.begin())
    {
        addIssue(KernelSubsystem, ModuleManagerInitFailed, "Module manager failed to initialize", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    for (Module* module : moduleManager_.modules())
    {
        if (!module->isEnabled())
        {
            continue;
        }

        if (!module->configure(*this) &&
            !handleModuleFailure(*module, ModuleConfigureFailed, "Module configure failed"))
        {
            return false;
        }

        if (!module->isEnabled())
        {
            continue;
        }

        if (!module->setup(*this) && !handleModuleFailure(*module, ModuleSetupFailed, "Module setup failed"))
        {
            return false;
        }

        if (!module->isEnabled())
        {
            continue;
        }

        if (!module->registerCommandHandlers(commandBus_) &&
            !handleModuleFailure(*module, ModuleCommandRegistrationFailed, "Module command registration failed"))
        {
            return false;
        }

        if (!module->isEnabled())
        {
            continue;
        }

        if (!module->registerQueryHandlers(queryBus_) &&
            !handleModuleFailure(*module, ModuleQueryRegistrationFailed, "Module query registration failed"))
        {
            return false;
        }
    }

    if (!applyPendingModulePalettes())
    {
        addIssue(PaletteSubsystem, PaletteSetupFailed, "Module palette registration failed", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    return true;
}

bool Kernel::registerBuiltInModules()
{
    if (!builtInModules_.empty())
    {
        return true;
    }

    builtInModules_ = createBuiltInModules();
    for (const std::unique_ptr<Module>& module : builtInModules_)
    {
        if (module == nullptr || !moduleManager_.registerModule(*module))
        {
            return false;
        }
    }

    return true;
}

bool Kernel::begin()
{
    if (phase_ == KernelPhase::Starting || phase_ == KernelPhase::Running)
    {
        return true;
    }

    if (phase_ != KernelPhase::SettingUp)
    {
        return handleInvalidTransition(KernelPhase::SettingUp, "begin");
    }

    if (!hardwareManager_.ready())
    {
        addIssue(KernelSubsystem, ServiceNotReady, "Hardware manager must be ready before begin", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!transitionTo(KernelPhase::Starting))
    {
        return false;
    }

    for (Module* module : moduleManager_.modules())
    {
        if (!module->isEnabled())
        {
            continue;
        }

        if (!module->begin(*this) && !handleModuleFailure(*module, ModuleBeginFailed, "Module begin failed"))
        {
            return false;
        }
    }

    if (!applyPendingModulePalettes())
    {
        addIssue(PaletteSubsystem, PaletteSetupFailed, "Module palette registration failed", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!startRegisteredTasks())
    {
        addIssue(KernelSubsystem, KernelTaskStartFailed, "Kernel task startup failed", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!transitionTo(KernelPhase::Running))
    {
        return false;
    }

    if (degradedStartup_)
    {
        return transitionTo(KernelPhase::Degraded);
    }

    return true;
}

void Kernel::loop()
{
    if (ownedRenderPipeline_ != nullptr && (phase_ == KernelPhase::Running || phase_ == KernelPhase::Degraded))
    {
        (void)ownedRenderPipeline_->loop(currentTimeMs());
    }
}

KernelPhase Kernel::phase() const
{
    return phase_;
}

std::span<const StartupIssue> Kernel::startupIssues() const
{
    return std::span<const StartupIssue>(startupIssues_.data(), startupIssueCount_);
}

bool Kernel::isDegraded() const
{
    return phase_ == KernelPhase::Degraded;
}

bool Kernel::isFaulted() const
{
    return phase_ == KernelPhase::Faulted;
}

bool Kernel::registerTask(KernelTaskRegistration task)
{
    if (task.name.empty() || task.owner.empty() || task.entryPoint == nullptr)
    {
        return false;
    }

    if (!isValidTaskCoreAffinity(task.coreAffinity))
    {
        return false;
    }

    if (findTask(task.name) != nullptr)
    {
        return false;
    }

    tasks_.push_back(std::move(task));

    if (!tasksStarted_)
    {
        return true;
    }

    KernelTaskRegistration& registeredTask = tasks_.back();

#ifdef NATIVE_BUILD
    registeredTask.started = true;
    registeredTask.nativeHandle = reinterpret_cast<void*>(1);
    return true;
#else
    if (startKernelTask(registeredTask) != pdPASS)
    {
        tasks_.pop_back();
        return false;
    }

    return true;
#endif
}

std::span<const KernelTaskRegistration> Kernel::tasks() const
{
    return std::span<const KernelTaskRegistration>(tasks_.data(), tasks_.size());
}

bool Kernel::hasTask(const std::string_view name) const
{
    return findTask(name) != nullptr;
}

bool Kernel::isTaskStarted(const std::string_view name) const
{
    const KernelTaskRegistration* task = findTask(name);
    return task != nullptr && task->started;
}

CommandBus& Kernel::commands()
{
    return commandBus_;
}

const CommandBus& Kernel::commands() const
{
    return commandBus_;
}

QueryBus& Kernel::queries()
{
    return queryBus_;
}

const QueryBus& Kernel::queries() const
{
    return queryBus_;
}

ControlCatalogProvider& Kernel::controlCatalog()
{
    return controlCatalogProvider_;
}

const ControlCatalogProvider& Kernel::controlCatalog() const
{
    return controlCatalogProvider_;
}

ControlDispatcher& Kernel::controlDispatcher()
{
    return controlDispatcher_;
}

const ControlDispatcher& Kernel::controlDispatcher() const
{
    return controlDispatcher_;
}

Logger& Kernel::logger()
{
    return logger_;
}

const Logger& Kernel::logger() const
{
    return logger_;
}

bool Kernel::registerModulePalette(std::string_view sourceModule, std::string paletteId, std::string displayName,
                                   std::vector<Render::EffectParameterDescriptor> parameters,
                                   RuntimePaletteFactory factory)
{
    if (!isPaletteRegistrationPhase(phase_) || sourceModule.empty() || !paletteManager_.ready())
    {
        return false;
    }

    if (!validateModulePaletteDefinition(paletteId, displayName, parameters, factory))
    {
        return false;
    }

    for (const PaletteCatalogEntry& existing : paletteManager_.palettes())
    {
        if (existing.id == paletteId)
        {
            return false;
        }
    }

    for (const ModulePaletteContribution& contribution : pendingModulePalettes_)
    {
        if (contribution.paletteId == paletteId)
        {
            return false;
        }
    }

    pendingModulePalettes_.push_back(ModulePaletteContribution{std::string(sourceModule), std::move(paletteId),
                                                               std::move(displayName), std::move(parameters),
                                                               std::move(factory)});
    return true;
}

PaletteCatalogStore& Kernel::palettes()
{
    return paletteManager_;
}

const PaletteCatalogStore& Kernel::palettes() const
{
    return paletteManager_;
}

EffectManager& Kernel::effects()
{
    return effectManager_;
}

const EffectManager& Kernel::effects() const
{
    return effectManager_;
}

ModuleManager& Kernel::modules()
{
    return moduleManager_;
}

const ModuleManager& Kernel::modules() const
{
    return moduleManager_;
}

bool Kernel::startRegisteredTasks()
{
    if (tasksStarted_)
    {
        return true;
    }

    for (KernelTaskRegistration& task : tasks_)
    {
        if (task.started)
        {
            continue;
        }

#ifdef NATIVE_BUILD
        task.started = true;
        task.nativeHandle = reinterpret_cast<void*>(1);
#else
        if (startKernelTask(task) != pdPASS)
        {
            return false;
        }
#endif
    }

    tasksStarted_ = true;
    return true;
}

bool Kernel::applyPendingModulePalettes()
{
    if (pendingModulePalettes_.empty())
    {
        return true;
    }

    for (const ModulePaletteContribution& contribution : pendingModulePalettes_)
    {
        if (!paletteManager_.registerPalette(contribution.paletteId, contribution.displayName, contribution.parameters,
                                             contribution.factory))
        {
            return false;
        }
    }

    pendingModulePalettes_.clear();
    return true;
}

KernelTaskRegistration* Kernel::findTask(const std::string_view name)
{
    for (KernelTaskRegistration& task : tasks_)
    {
        if (task.name == name)
        {
            return &task;
        }
    }

    return nullptr;
}

const KernelTaskRegistration* Kernel::findTask(const std::string_view name) const
{
    for (const KernelTaskRegistration& task : tasks_)
    {
        if (task.name == name)
        {
            return &task;
        }
    }

    return nullptr;
}

bool Kernel::unregisterTasksByOwner(const std::string_view owner)
{
    const std::size_t before = tasks_.size();
    tasks_.erase(std::remove_if(tasks_.begin(), tasks_.end(), [owner](const KernelTaskRegistration& task)
                                { return task.owner == owner && !task.started; }),
                 tasks_.end());
    return tasks_.size() != before;
}

bool Kernel::registerBaselineContracts()
{
    if (baselineContractsRegistered_)
    {
        return true;
    }

    systemControlService_.bindHandlers(rebootCommandHandler_, turnOffLightsCommandHandler_,
                                       getSystemStateQueryHandler_);
    if (!systemControlService_.registerHandlers(commandBus_, queryBus_, KernelSubsystem, rebootCommandHandler_,
                                                turnOffLightsCommandHandler_, getSystemStateQueryHandler_))
    {
        addIssue(KernelSubsystem, KernelCommandRegistrationFailed, "Baseline command registration failed", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!paletteManager_.registerControlHandlers(commandBus_, queryBus_, PaletteSubsystem))
    {
        addIssue(KernelSubsystem, KernelQueryRegistrationFailed, "Baseline palette contract registration failed", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!renderingManager_.registerControlHandlers(commandBus_, queryBus_, RenderingSubsystem))
    {
        addIssue(KernelSubsystem, KernelQueryRegistrationFailed, "Baseline rendering contract registration failed",
                 true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!systemControlService_.registerCatalog(controlCatalogProvider_, KernelSubsystem) ||
        !systemControlService_.registerDispatcher(controlDispatcher_, KernelSubsystem) ||
        !paletteManager_.registerControlCatalog(controlCatalogProvider_, PaletteSubsystem) ||
        !paletteManager_.registerControlDispatcher(controlDispatcher_, PaletteSubsystem) ||
        !renderingManager_.registerControlCatalog(controlCatalogProvider_, RenderingSubsystem) ||
        !renderingManager_.registerControlDispatcher(controlDispatcher_, RenderingSubsystem) ||
        !controlCatalogProvider_.registerQueryContract<GetControlCatalogQuery, ControlCatalogReadModel>(
            KernelSubsystem) ||
        !controlDispatcher_.registerQuery<GetControlCatalogQuery, ControlCatalogReadModel>(KernelSubsystem) ||
        !controlCatalogProvider_.registerQueryContract<EffectControl::GetEffectCatalogQuery,
                                                       EffectControl::EffectCatalogReadModel>(EffectSubsystem) ||
        !controlDispatcher_.registerQuery<EffectControl::GetEffectCatalogQuery, EffectControl::EffectCatalogReadModel>(
            EffectSubsystem) ||
        !controlCatalogProvider_.registerQueryContract<GetModuleCatalogQuery, ModuleCatalogReadModel>(
            KernelSubsystem) ||
        !controlDispatcher_.registerQuery<GetModuleCatalogQuery, ModuleCatalogReadModel>(KernelSubsystem))
    {
        addIssue(KernelSubsystem, KernelQueryRegistrationFailed, "Baseline control catalog registration failed", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    controlCatalogQueryHandler_.bind(controlCatalogProvider_);
    if (!queryBus_.registerHandler<GetControlCatalogQuery, ControlCatalogReadModel>(KernelSubsystem,
                                                                                    controlCatalogQueryHandler_))
    {
        addIssue(KernelSubsystem, KernelQueryRegistrationFailed, "Baseline query registration failed", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    moduleCatalogQueryHandler_.bind(moduleManager_, commandBus_, queryBus_);
    if (!queryBus_.registerHandler<GetModuleCatalogQuery, ModuleCatalogReadModel>(KernelSubsystem,
                                                                                  moduleCatalogQueryHandler_))
    {
        addIssue(KernelSubsystem, KernelQueryRegistrationFailed, "Baseline query registration failed", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    effectCatalogQueryHandler_.bind(effectManager_);
    if (!queryBus_.registerHandler<EffectControl::GetEffectCatalogQuery, EffectControl::EffectCatalogReadModel>(
            EffectSubsystem, effectCatalogQueryHandler_))
    {
        addIssue(KernelSubsystem, KernelQueryRegistrationFailed, "Baseline query registration failed", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    baselineContractsRegistered_ = true;
    return true;
}

bool Kernel::handleInvalidTransition(KernelPhase expectedPhase, std::string_view attemptedAction)
{
    if (phase_ == KernelPhase::Faulted)
    {
        return false;
    }

    (void)expectedPhase;
    (void)attemptedAction;
    addIssue(KernelSubsystem, KernelInvalidPhaseTransition, "Lifecycle call attempted in the wrong kernel phase", true);
    (void)transitionTo(KernelPhase::Faulted);
    return false;
}

void Kernel::logCommandExecution(std::string_view typeKey, const CommandContext& context, const CommandResult& result)
{
    std::string message = result.ok ? "Command succeeded" : "Command failed";
    message += ": type=";
    message += typeKey;
    message += ", code=";
    message += result.code;
    message += ", source=";
    message += controlSourceName(context.source);

    if (!context.actor.empty())
    {
        message += ", actor=";
        message += context.actor;
    }

    if (!result.message.empty())
    {
        message += ", message=";
        message += result.message;
    }

    std::string scope = std::string("command:") + std::string(typeKey);

    if (result.ok)
    {
        logger_.info(std::move(message), std::move(scope), result.correlationId);
        return;
    }

    logger_.warn(std::move(message), std::move(scope), result.correlationId);
}

bool Kernel::handleModuleFailure(const Module& module, std::string_view code, std::string_view message)
{
    commandBus_.unregisterOwner(module.name());
    queryBus_.unregisterOwner(module.name());
    (void)controlCatalogProvider_.unregisterProvider(module.name());
    (void)controlDispatcher_.unregisterProvider(module.name());
    (void)unregisterTasksByOwner(module.name());
    discardPendingModulePalettes(module.name());
    addIssue(module.name(), code, message, module.isCritical());

    if (module.isCritical())
    {
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    (void)moduleManager_.disableModule(module.name());
    degradedStartup_ = true;
    return true;
}

void Kernel::discardPendingModulePalettes(std::string_view sourceModule)
{
    pendingModulePalettes_.erase(std::remove_if(pendingModulePalettes_.begin(), pendingModulePalettes_.end(),
                                                [sourceModule](const ModulePaletteContribution& contribution)
                                                { return contribution.sourceModule == sourceModule; }),
                                 pendingModulePalettes_.end());
}

bool Kernel::transitionTo(KernelPhase nextPhase)
{
    switch (phase_)
    {
        case KernelPhase::Constructed:
            if (nextPhase == KernelPhase::Configuring || nextPhase == KernelPhase::Faulted)
            {
                phase_ = nextPhase;
                return true;
            }
            break;
        case KernelPhase::Configuring:
            if (nextPhase == KernelPhase::SettingUp || nextPhase == KernelPhase::Faulted)
            {
                phase_ = nextPhase;
                return true;
            }
            break;
        case KernelPhase::SettingUp:
            if (nextPhase == KernelPhase::Starting || nextPhase == KernelPhase::Faulted)
            {
                phase_ = nextPhase;
                return true;
            }
            break;
        case KernelPhase::Starting:
            if (nextPhase == KernelPhase::Running || nextPhase == KernelPhase::Faulted)
            {
                phase_ = nextPhase;
                return true;
            }
            break;
        case KernelPhase::Running:
            if (nextPhase == KernelPhase::Degraded)
            {
                phase_ = nextPhase;
                return true;
            }
            break;
        case KernelPhase::Degraded:
        case KernelPhase::Faulted:
            break;
    }

    return false;
}

void Kernel::addIssue(std::string_view subsystem, std::string_view code, std::string_view message, bool isCritical)
{
    std::string formattedMessage;
    formattedMessage.reserve(code.size() + message.size() + 2);
    formattedMessage.append(code.data(), code.size());
    formattedMessage.append(": ");
    formattedMessage.append(message.data(), message.size());

    std::optional<std::string> scope = std::string(subsystem);
    if (isCritical)
    {
        logger_.critical(std::move(formattedMessage), std::move(scope));
    }
    else
    {
        logger_.error(std::move(formattedMessage), std::move(scope));
    }

    if (startupIssueCount_ >= startupIssues_.size())
    {
        return;
    }

    startupIssues_[startupIssueCount_] = StartupIssue{subsystem, code, message, isCritical};
    startupIssueCount_ += 1;
}

} // namespace PicoLED