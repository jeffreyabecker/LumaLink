#pragma once

#include <memory>
#include <vector>

#include "module/Module.h"
#include "modules/effects_core/EffectsCoreModule.h"
#include "modules/fire/FireModule.h"
#include "modules/serial_control/SerialControlModule.h"

namespace PicoLED
{

inline std::vector<std::unique_ptr<Module>> createBuiltInModules()
{
    std::vector<std::unique_ptr<Module>> modules;
    modules.push_back(std::make_unique<EffectsCoreModule>());
    modules.push_back(std::make_unique<PicoLED::Fire::FireModule>());
    modules.push_back(std::make_unique<SerialControlModule>());
    return modules;
}

} // namespace PicoLED
