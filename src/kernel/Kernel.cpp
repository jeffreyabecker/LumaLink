#include "kernel/Kernel.h"

#include "msgbus/effects/EffectCatalogMessageRegistration.h"
#include "msgbus/palettes/PaletteCatalogMessageRegistration.h"
#include "msgbus/presets/PresetValueMessageRegistration.h"
#include "msgbus/rendering/RenderingMessageRegistration.h"
#include "msgbus/system/SystemControlMessageRegistration.h"
#include "module/Module.h"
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
constexpr std::string_view ModuleEffectRegistrationFailed = "MODULE_EFFECT_REGISTRATION_FAILED";
constexpr std::string_view ModulePaletteRegistrationFailed = "MODULE_PALETTE_REGISTRATION_FAILED";
constexpr std::string_view ModuleSetupFailed = "MODULE_SETUP_FAILED";
constexpr std::string_view ModuleBeginFailed = "MODULE_BEGIN_FAILED";
constexpr std::string_view KernelMessageRegistrationFailed = "KERNEL_MESSAGE_REGISTRATION_FAILED";
constexpr std::string_view KernelTaskStartFailed = "KERNEL_TASK_START_FAILED";

} // namespace

Kernel::Kernel(ConfigurationManager& configurationManager, HardwareManager& hardwareManager,
               PaletteCatalogStore& paletteManager, PresetValueStore& presetValueStore,
               RenderingManager& renderingManager, ModuleManager& moduleManager, Logger& logger)
    : ownedEffectManager_(std::make_unique<EffectManager>()), configurationManager_(configurationManager),
      hardwareManager_(hardwareManager), paletteManager_(paletteManager), presetValueStore_(presetValueStore),
      effectManager_(*ownedEffectManager_), renderingManager_(renderingManager), moduleManager_(moduleManager),
      logger_(logger)
{
    renderingManager_.bindEffectManager(effectManager_);
    ownedRenderCommandQueue_ = std::make_unique<InMemoryRenderCommandQueue>();
    renderingManager_.bindRenderCommandQueue(*ownedRenderCommandQueue_);
    ownedRenderPipeline_ =
        std::make_unique<RenderPipeline>(*ownedRenderCommandQueue_, &effectManager_, &paletteManager_);
}

Kernel::Kernel(ConfigurationManager& configurationManager, HardwareManager& hardwareManager,
               PaletteCatalogStore& paletteManager, ModuleManager& moduleManager, Logger& logger)
    : ownedRenderingManager_(std::make_unique<RenderingManager>(configurationManager)),
      ownedEffectManager_(std::make_unique<EffectManager>()),
      ownedPresetValueStore_(std::make_unique<PresetValueStore>(configurationManager)),
      configurationManager_(configurationManager), hardwareManager_(hardwareManager), paletteManager_(paletteManager),
      presetValueStore_(*ownedPresetValueStore_), effectManager_(*ownedEffectManager_),
      renderingManager_(*ownedRenderingManager_), moduleManager_(moduleManager), logger_(logger)
{
    renderingManager_.bindEffectManager(effectManager_);
    ownedRenderCommandQueue_ = std::make_unique<InMemoryRenderCommandQueue>();
    renderingManager_.bindRenderCommandQueue(*ownedRenderCommandQueue_);
    ownedRenderPipeline_ =
        std::make_unique<RenderPipeline>(*ownedRenderCommandQueue_, &effectManager_, &paletteManager_);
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

    if (!registerBaselineMessages())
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

    if (!paletteManager_.begin())
    {
        addIssue(PaletteSubsystem, PaletteSetupFailed, "Palette manager failed to initialize", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!presetValueStore_.begin())
    {
        addIssue("preset", ServiceNotReady, "Preset value store failed to initialize", true);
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
        if (hasFailedModule(module->name()))
        {
            continue;
        }

        if (!module->configure(*this) &&
            !handleModuleFailure(*module, ModuleConfigureFailed, "Module configure failed"))
        {
            return false;
        }

        if (hasFailedModule(module->name()))
        {
            continue;
        }

        if (!module->registerEffects(effectManager_) &&
            !handleModuleFailure(*module, ModuleEffectRegistrationFailed, "Module effect registration failed"))
        {
            return false;
        }

        if (hasFailedModule(module->name()))
        {
            continue;
        }

        if (!module->registerPalettes(paletteManager_) &&
            !handleModuleFailure(*module, ModulePaletteRegistrationFailed, "Module palette registration failed"))
        {
            return false;
        }

        if (!module->setup(*this) && !handleModuleFailure(*module, ModuleSetupFailed, "Module setup failed"))
        {
            return false;
        }

        if (hasFailedModule(module->name()))
        {
            continue;
        }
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
        if (hasFailedModule(module->name()))
        {
            continue;
        }

        if (!module->begin(*this) && !handleModuleFailure(*module, ModuleBeginFailed, "Module begin failed"))
        {
            return false;
        }
    }

    if (!tasks_.startAll())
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

Tasks& Kernel::tasks()
{
    return tasks_;
}

MessageBus& Kernel::messageBus()
{
    return messageBus_;
}

Logger& Kernel::logger()
{
    return logger_;
}

PaletteCatalogStore& Kernel::palettes()
{
    return paletteManager_;
}

EffectManager& Kernel::effects()
{
    return effectManager_;
}

ModuleManager& Kernel::modules()
{
    return moduleManager_;
}

bool Kernel::hasFailedModule(std::string_view name) const
{
    for (const std::string& failedModule : failedModules_)
    {
        if (failedModule == name)
        {
            return true;
        }
    }

    return false;
}

bool Kernel::registerBaselineMessages()
{
    if (baselineMessagesRegistered_)
    {
        return true;
    }

    if (!MsgBus::System::registerSystemControlMessages(messageBus_) ||
        !MsgBus::Palettes::registerPaletteCatalogMessages(messageBus_, paletteManager_) ||
        !MsgBus::Effects::registerEffectCatalogMessages(messageBus_, effectManager_) ||
        !MsgBus::Presets::registerPresetValueMessages(messageBus_, presetValueStore_) ||
        !MsgBus::Rendering::registerRenderingMessages(messageBus_, renderingManager_))
    {
        addIssue(KernelSubsystem, KernelMessageRegistrationFailed, "Baseline message registration failed", true);
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    baselineMessagesRegistered_ = true;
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

bool Kernel::handleModuleFailure(const Module& module, std::string_view code, std::string_view message)
{
    messageBus_.unregisterOwner(module.name());
    (void)tasks_.unregisterPendingByOwner(module.name());
    addIssue(module.name(), code, message, module.isCritical());

    if (module.isCritical())
    {
        (void)transitionTo(KernelPhase::Faulted);
        return false;
    }

    if (!hasFailedModule(module.name()))
    {
        failedModules_.push_back(std::string(module.name()));
    }

    degradedStartup_ = true;
    return true;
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