#pragma once

#include "PicoLedBuild.h"

#include "module/ModuleManager.h"
#include "module/ModuleRegistration.h"

#if PICOLED_ENABLE_MODULE_BOOT
#include "module/BootModule.h"
#endif

#if PICOLED_ENABLE_MODULE_EFFECTS_CORE
#include "modules/effects_core/EffectsCoreModule.h"
#endif

#if PICOLED_ENABLE_MODULE_FIRE
#include "modules/fire/FireModule.h"
#endif

#if PICOLED_ENABLE_MODULE_SERIAL_CONTROL
#include "modules/serial_control/SerialControlModule.h"
#endif

namespace PicoLED
{

[[nodiscard]] inline bool initializeModules(ModuleManager& moduleManager)
{
#if PICOLED_ENABLE_MODULE_BOOT
    if (!moduleManager.add(ModuleRegistration::create<BootModule>()))
    {
        return false;
    }
#endif

#if PICOLED_ENABLE_MODULE_EFFECTS_CORE
    if (!moduleManager.add(ModuleRegistration::create<EffectsCoreModule>()))
    {
        return false;
    }
#endif

#if PICOLED_ENABLE_MODULE_FIRE
    if (!moduleManager.add(ModuleRegistration::create<PicoLED::Fire::FireModule>()))
    {
        return false;
    }
#endif

#if PICOLED_ENABLE_MODULE_SERIAL_CONTROL
    if (!moduleManager.add(ModuleRegistration::create<SerialControlModule>()))
    {
        return false;
    }
#endif

    return true;
}

} // namespace PicoLED
