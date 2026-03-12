#include "module/EffectModule.h"

#include "kernel/EffectManager.h"
#include "kernel/Kernel.h"

namespace PicoLED
{

bool EffectRegistrar::registerEffect(Render::EffectRegistration registration)
{
    return effectManager_.registerEffectFromModule(sourceModule_, std::move(registration));
}

bool EffectModule::configure(Kernel& kernel)
{
    if (!onConfigure(kernel))
    {
        return false;
    }

    if (!isEnabled())
    {
        return true;
    }

    return runEffectRegistration(kernel, EffectModuleRegistrationPhase::Configure);
}

bool EffectModule::setup(Kernel& kernel)
{
    if (!onSetup(kernel))
    {
        return false;
    }

    if (!isEnabled())
    {
        return true;
    }

    return runEffectRegistration(kernel, EffectModuleRegistrationPhase::Setup);
}

bool EffectModule::runEffectRegistration(Kernel& kernel, EffectModuleRegistrationPhase currentPhase)
{
    if (effectsRegistered_ || registrationPhase_ != currentPhase)
    {
        return true;
    }

    if (!name().starts_with(EffectModuleNamePrefix))
    {
        return false;
    }

    EffectRegistrar registrar(kernel.effects(), name());
    if (!registerEffects(registrar))
    {
        return false;
    }

    effectsRegistered_ = true;
    return true;
}

} // namespace PicoLED