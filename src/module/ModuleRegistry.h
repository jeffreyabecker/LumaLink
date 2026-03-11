#pragma once

#include "modules/serial_control/SerialControlModule.h"

namespace PicoLED
{

class ModuleManager;
class Kernel;

inline void registerModules(ModuleManager& moduleManager, Kernel&)
{
    static SerialControlModule serialControlModule;
    (void)moduleManager.registerModule(serialControlModule);
}

} // namespace PicoLED
