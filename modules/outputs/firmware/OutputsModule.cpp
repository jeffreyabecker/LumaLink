#include "modules/outputs/firmware/OutputsModule.h"

#include "ICreateRenderingResources.h"
#if LUMALINK_PLATFORM_ARDUINO
#include "modules/outputs/firmware/platform/arduino/ClockedOutput.h"
#include "modules/outputs/firmware/platform/arduino/LightOutput.h"
#include "modules/outputs/firmware/platform/arduino/OneWireOutput.h"
#endif
namespace lumalink
{

namespace
{

} // namespace

OutputsModule::OutputsModule(Logger& logger) : Module(ModuleName, true), logger_(logger)
{
    (void)logger_;
    descriptors_ = std::vector<std::unique_ptr<OutputTypeDescriptor>>();

#if LUMALINK_PLATFORM_ARDUINO

    descriptors_.push_back(std::make_unique<DotStarOutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<Lpd8806OutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<Lpd6803OutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<Ws2801OutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<P9813OutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<PwmLightOutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<Ws2812xOutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<Tm1829OutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<Tm1814OutputTypeDescriptor>());
#endif
}

OutputsModule::~OutputsModule() = default;

bool OutputsModule::initialize(ServiceRegistry& services)
{
    if (registered_)
    {
        return true;
    }

    ICreateRenderingResources* renderingResources =
        services.find<ICreateRenderingResources>(ServiceRegistry::ICreateRenderingResourcesServiceTag);
    if (renderingResources == nullptr)
    {
        return false;
    }

    registered_ = true;
    for (const auto& descriptor : descriptors_)
    {
        registered_ = renderingResources->registerOutputType(*descriptor) && registered_;
    }

    return registered_;
}

bool OutputsModule::configure(ServiceRegistry& services)
{
    (void)services;
    return registered_;
}

} // namespace lumalink