#pragma once

#include "modules/effects_core/EffectsCoreModule.h"
#include "modules/serial_control/SerialControlModule.h"

namespace PicoLED
{

class ModuleManager;
class Kernel;

inline void registerModules(ModuleManager& moduleManager, Kernel&)
{
    static EffectsCoreModule effectsCoreModule;
    static SerialControlModule serialControlModule;

    (void)moduleManager.registerModule(effectsCoreModule);
    (void)moduleManager.registerModule(serialControlModule);
}

} // namespace PicoLED
