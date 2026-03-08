#include "kernel/Kernel.h"

namespace PicoLED
{

namespace
{

constexpr std::string_view KernelSubsystem = "kernel";
constexpr std::string_view ConfigSubsystem = "config";
constexpr std::string_view HardwareSubsystem = "hardware";

constexpr std::string_view KernelInvalidPhaseTransition = "KERNEL_INVALID_PHASE_TRANSITION";
constexpr std::string_view ConfigLoadFailed = "CFG_LOAD_FAILED";
constexpr std::string_view ServiceNotReady = "SERVICE_NOT_READY";
constexpr std::string_view HardwareSetupFailed = "HARDWARE_SETUP_FAILED";

} // namespace

Kernel::Kernel(ConfigurationManager& configurationManager, HardwareManager& hardwareManager)
    : configurationManager_(configurationManager),
      hardwareManager_(hardwareManager)
{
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

    return transitionTo(KernelPhase::Running);
}

void Kernel::loop()
{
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

bool Kernel::handleInvalidTransition(KernelPhase expectedPhase, std::string_view attemptedAction)
{
    if (phase_ == KernelPhase::Faulted)
    {
        return false;
    }

    (void)expectedPhase;
    (void)attemptedAction;
    addIssue(KernelSubsystem,
             KernelInvalidPhaseTransition,
             "Lifecycle call attempted in the wrong kernel phase",
             true);
    (void)transitionTo(KernelPhase::Faulted);
    return false;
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
    if (startupIssueCount_ >= startupIssues_.size())
    {
        return;
    }

    startupIssues_[startupIssueCount_] = StartupIssue{subsystem, code, message, isCritical};
    startupIssueCount_ += 1;
}

} // namespace PicoLED