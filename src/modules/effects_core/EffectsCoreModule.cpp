#include "modules/effects_core/EffectsCoreModule.h"

namespace PicoLED
{

EffectsCoreModule::EffectsCoreModule()
    : EffectModule(ModuleName, EffectModuleRegistrationPhase::Configure, 20, false, true)
{
}

bool EffectsCoreModule::registerEffects(EffectRegistrar& registrar)
{
    (void)registrar;
    return true;
}

} // namespace PicoLED