#include "modules/outputs/firmware/OutputsModule.h"

#include "modules/outputs/firmware/registration/OutputsRegistration.h"
#include "render/OutputFactory.h"

namespace lumalink
{

OutputsModule::OutputsModule() : Module(ModuleName, StartupRequiredRank, true)
{
    descriptors_ = outputs_registration::makeBuiltInOutputTypeDescriptors();
}

OutputsModule::~OutputsModule() = default;

bool OutputsModule::initialize(ServiceRegistry& services)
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

bool OutputsModule::configure(ServiceRegistry& services)
{
    (void)services;
    return registered_;
}

} // namespace lumalink