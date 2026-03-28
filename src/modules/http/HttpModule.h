#pragma once

#include <memory>

#include "module/Module.h"
#include "kernel/Tasks.h"
#include "platform/IFileSystem.h"
#include "platform/IHttpServer.h"

namespace PicoLED
{

class Logger;
class HttpModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "http";

    HttpModule();
    ~HttpModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    bool start(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

  private:
    [[nodiscard]] bool registerHttpTask();
    bool configureRoutes();
    void publishServices(ServiceRegistry& services);

    IFileSystem* filesystem_ = nullptr;
    ITransportFactory* transportFactory_ = nullptr;
    Logger* logger_ = nullptr;
    Tasks* tasks_ = nullptr;
    MessageBus* messageBus_ = nullptr;
    uint16_t* listenPort_ = nullptr;
    std::unique_ptr<HttpServer> server_{};
    bool started_ = false;
    bool taskRegistered_ = false;
};

} // namespace PicoLED