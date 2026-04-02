#include "modules/http/firmware/HttpModule.h"

#include <string>

#include "kernel/Tasks.h"
#include "observability/Logger.h"
#include "platform/IHttpServer.h"
#include "platform/ITransportFactory.h"

namespace PicoLED
{

namespace
{

constexpr uint16_t HttpModuleRank = 50;

} // namespace

HttpModule::HttpModule() : Module(ModuleName, HttpModuleRank, false)
{
}

bool HttpModule::initialize(ServiceRegistry& services)
{
    refreshDependencies(services);
    publishServices(services);
    return true;
}

bool HttpModule::configure(ServiceRegistry& services)
{
    refreshDependencies(services);
    publishServices(services);
    return true;
}

bool HttpModule::start(ServiceRegistry& services)
{
    refreshDependencies(services);
    publishServices(services);

    if (logger_ != nullptr)
    {
        logger_->info("HTTP rebuild skeleton active without route registration",
                      std::string("module:") + std::string(ModuleName));
    }

    return true;
}

void HttpModule::shutdown(ServiceRegistry& services)
{
    publishServices(services);
}

void HttpModule::refreshDependencies(ServiceRegistry& services)
{
    logger_ = services.find<Logger>(ServiceRegistry::LoggerServiceTag);
    transportFactory_ = services.find<ITransportFactory>(ServiceRegistry::NetworkTransportFactoryServiceTag);
    tasks_ = services.find<Tasks>(ServiceRegistry::TasksServiceTag);
    listenPort_ = services.find<uint16_t>(ServiceRegistry::HttpListenPortServiceTag);
}

void HttpModule::publishServices(ServiceRegistry& services) const
{
    services.set(ServiceRegistry::HttpServerServiceTag, static_cast<HttpServer*>(nullptr));
    services.set(ServiceRegistry::HttpServerConfigServiceTag, static_cast<HttpServerConfig*>(nullptr));
}

} // namespace PicoLED