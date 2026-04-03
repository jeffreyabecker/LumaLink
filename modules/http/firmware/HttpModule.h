#pragma once

#include <cstdint>
#include <memory>
#include <stop_token>

#include "module/Module.h"
#include "platform/IHttpServer.h"
#include "platform/ITransportFactory.h"

namespace PicoLED
{

class Logger;
class Tasks;
class RenderingManager;
class OutputFactory;

class HttpModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "http";

    HttpModule();

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    bool start(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

  private:
    bool ensureServer(ServiceRegistry& services);
    bool ensureServerTask();
    void refreshDependencies(ServiceRegistry& services);
    void publishServices(ServiceRegistry& services);
    void serviceServer(std::stop_token stopToken);

    Logger* logger_ = nullptr;
    ITransportFactory* transportFactory_ = nullptr;
    Tasks* tasks_ = nullptr;
    uint16_t* listenPort_ = nullptr;
    RenderingManager* renderingManager_ = nullptr;
    OutputFactory* outputFactory_ = nullptr;
    std::unique_ptr<FriendlyHttpServer> server_{};
    bool taskRegistered_ = false;
    bool serverStarted_ = false;
    bool renderingRoutesRegistered_ = false;
};

} // namespace PicoLED