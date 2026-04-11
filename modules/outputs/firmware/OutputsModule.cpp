#include "modules/outputs/firmware/OutputsModule.h"

#include "render/OutputFactory.h"
#include "modules/outputs/firmware/DebugOnlyOutput.h"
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

OutputsModule::OutputsModule() : Module(ModuleName, true)
{
    descriptors_ = std::vector<std::unique_ptr<OutputTypeDescriptor>>();
    descriptors_.push_back(std::make_unique<DebugOnlyOutputTypeDescriptor>());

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