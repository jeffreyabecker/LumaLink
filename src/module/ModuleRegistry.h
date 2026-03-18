#pragma once

#include "module/ModuleManager.h"
#include "module/ModuleRegistration.h"
#include "module/BootModule.h"
#include "modules/effects_core/EffectsCoreModule.h"
#include "modules/fire/FireModule.h"
#include "modules/serial_control/SerialControlModule.h"

namespace PicoLED
{

[[nodiscard]] inline bool initializeModules(ModuleManager& moduleManager)
{
    return moduleManager.add(ModuleRegistration::create<BootModule>()) &&
           moduleManager.add(ModuleRegistration::create<EffectsCoreModule>()) &&
           moduleManager.add(ModuleRegistration::create<PicoLED::Fire::FireModule>()) &&
           moduleManager.add(ModuleRegistration::create<SerialControlModule>());
}

} // namespace PicoLED
