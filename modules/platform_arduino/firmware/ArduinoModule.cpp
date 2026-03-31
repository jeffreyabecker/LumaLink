#include "modules/platform_arduino/firmware/ArduinoModule.h"

#include "modules/platform_arduino/firmware/ArduinoOutputTypeDescriptors.h"
#include "render/OutputFactory.h"

namespace PicoLED
{

ArduinoModule::ArduinoModule() : Module(ModuleName, StartupRequiredRank, true)
{
    descriptors_ = ArduinoOutputTypeDescriptors::makeArduinoOutputTypeDescriptors();
}

ArduinoModule::~ArduinoModule() = default;

bool ArduinoModule::initialize(ServiceRegistry& services)
{
    if (registered_)
    {
        return true;
    }

    OutputFactory* outputFactory = services.find<OutputFactory>(ServiceRegistry::OutputFactoryServiceTag);
    if (outputFactory == nullptr)
    {
        return false;
    }

    registered_ = true;
    for (const auto& descriptor : descriptors_)
    {
        registered_ = outputFactory->registerOutputType(*descriptor) && registered_;
    }

    return registered_;
}

bool ArduinoModule::configure(ServiceRegistry& services)
{
    (void)services;
    return registered_;
}

} // namespace PicoLED
