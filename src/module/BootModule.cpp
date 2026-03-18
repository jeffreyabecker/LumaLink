#include "module/BootModule.h"

#include "kernel/Kernel.h"
#include "module/ModuleRegistry.h"

namespace PicoLED
{

BootModule::BootModule() : Module(ModuleName, StartupRequiredRank, true)
{
}

// bool BootModule::boot(Kernel& kernel)
// {
//     (void)kernel;
//     return true;
// }

// bool BootModule::initialize(Kernel& kernel)
// {
//     (void)kernel;
//     return true;
// }

// bool BootModule::configure(Kernel& kernel)
// {
//     (void)kernel;
//     return true;
// }

// bool BootModule::run(Kernel& kernel)
// {
//     (void)kernel;
//     return true;
// }

// bool BootModule::registerModules(Kernel& kernel)
// {
//     auto bootModule = std::make_unique<BootModule>();
//     if (!kernel.registerModule(std::move(bootModule)))
//     {
//         return false;
//     }

//     for (auto& child : createBuiltInModules())
//     {
//         if (!kernel.registerModule(std::move(child)))
//         {
//             return false;
//         }
//     }

//     return true;
// }

} // namespace PicoLED