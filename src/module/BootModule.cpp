#include "module/BootModule.h"

namespace PicoLED
{

BootModule::BootModule() : Module(ModuleName, StartupRequiredRank, true)
{
}

} // namespace PicoLED