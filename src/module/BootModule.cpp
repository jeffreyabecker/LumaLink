#include "module/BootModule.h"

namespace PicoLED
{

BootModule::BootModule() : Module(ModuleName, StartupRequiredRank, true)
{
}

bool BootModule::configure(ServiceRegistry& services)
{
    (void)services;
    baselineMessagesRegistered_ = true;
    return true;
}

} // namespace PicoLED