#include "modules/network/firmware/NetworkModule.h"

namespace lumalink
{

NetworkModule::NetworkModule() : Module(ModuleName, true)
{
}

bool NetworkModule::initialize(ServiceRegistry& services)
{
    if (transportFactory_ == nullptr)
    {
        transportFactory_ = std::make_unique<lumalink::platform::TransportFactory>();
        if (transportFactory_ == nullptr)
        {
            return false;
        }
    }

    publishServices(services);
    return true;
}

bool NetworkModule::configure(ServiceRegistry& services)
{
    if (transportFactory_ == nullptr)
    {
        transportFactory_ = std::make_unique<lumalink::platform::TransportFactory>();
        if (transportFactory_ == nullptr)
        {
            return false;
        }
    }

    publishServices(services);
    return true;
}

void NetworkModule::publishServices(ServiceRegistry& services) const
{
    services.set(ServiceRegistry::NetworkTransportFactoryServiceTag, transportFactory_.get());
}

} // namespace lumalink
