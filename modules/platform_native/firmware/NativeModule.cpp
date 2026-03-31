#include "modules/platform_native/firmware/NativeModule.h"

#include "modules/platform_native/firmware/NativeOutputTypeDescriptors.h"
#include "render/OutputFactory.h"

namespace PicoLED
{

NativeModule::NativeModule() : Module(ModuleName, StartupRequiredRank, true)
{
    descriptors_ = NativeOutputTypeDescriptors::makeNativeOutputTypeDescriptors();
}

NativeModule::~NativeModule() = default;

bool NativeModule::initialize(ServiceRegistry& services)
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

bool NativeModule::configure(ServiceRegistry& services)
{
    (void)services;
    return registered_;
}

} // namespace PicoLED
