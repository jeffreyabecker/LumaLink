#pragma once

#include "modules/palette_control/PaletteControlModule.h"

namespace PicoLED
{

class ModuleManager;
class Kernel;

inline void registerModules(ModuleManager& moduleManager, Kernel&)
{
    static PaletteControlModule paletteControlModule;
    (void)moduleManager.registerModule(paletteControlModule);
}

} // namespace PicoLED
