#pragma once

#include <cstdint>
#include <memory>

#include <LumaLinkHttp.h>
#include <LumaLinkPlatform.h>

#include "module/Module.h"
#include "modules/http/firmware/OpenApiBuilder.h"

namespace lumalink
{

class Logger;
class TaskContext;
class Tasks;
class SystemControlService;

} // namespace lumalink

namespace lumalink::module::http
{
class RenderingController;
class RenderingService;
class SystemController;

class Module : public lumalink::Module
{
  public:
    static constexpr std::string_view ModuleName = "http";

    Module(lumalink::Logger& logger);
    ~Module() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    bool start(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

  private:
    bool ensureServer(ServiceRegistry& services);
    bool ensureRoutes(ServiceRegistry& services);
    bool ensureServerTask();
    void captureDependencies(ServiceRegistry& services);
    void publishServices(ServiceRegistry& services);
    void serviceServer(lumalink::TaskContext& taskContext);

    lumalink::Logger& logger_;
    lumalink::platform::transport::ITransportFactory* transportFactory_ = nullptr;
    lumalink::Tasks* tasks_ = nullptr;
    uint16_t listenPort_ = 80;
    bool hasListenPort_ = false;
    lumalink::SystemControlService* systemControlService_ = nullptr;
    lumalink::platform::MonotonicClock serverClock_{};
    std::unique_ptr<lumalink::http::server::FriendlyWebServer<lumalink::http::server::HttpServerBase>> server_{};
    std::unique_ptr<openapi::OpenApiBuilder> openApiBuilder_{};
    std::unique_ptr<RenderingService> renderingService_{};
    std::unique_ptr<RenderingController> renderingController_{};
    std::unique_ptr<SystemController> systemController_{};
    bool taskRegistered_ = false;
    bool serverStarted_ = false;
    bool routesRegistered_ = false;
};

} // namespace lumalink::module::http