#pragma once

#include <cstdint>
#include <memory>

#include <LumaLinkHttp.h>
#include <LumaLinkPlatform.h>

#include "module/Module.h"
#include "modules/http/firmware/HttpOpenApiAccessor.h"

namespace lumalink
{

class Logger;
class TaskContext;
class Tasks;
class RenderingManager;
class OutputFactory;
class HardwareManager;
class EffectManager;
class PaletteCatalogStore;
class PresetValueStore;
class SceneManager;
class SceneApplicationService;
class IRuntimeControlSurface;
class HttpRenderingReadService;
class HttpRenderingMutationService;
class HttpRenderingReadController;
class HttpRenderingMutationController;
class HttpOpenApiController;
class HttpSystemController;
class HttpCatalogController;
class HttpPresetController;
class HttpSceneController;
class SystemControlService;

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
    bool ensureServer(ServiceRegistry& services);
    bool ensureRenderingRoutes(ServiceRegistry& services);
    bool ensureNonRenderingRoutes(ServiceRegistry& services);
    bool ensureServerTask();
    void refreshDependencies(ServiceRegistry& services);
    void publishServices(ServiceRegistry& services);
    void serviceServer(TaskContext& taskContext);

    Logger* logger_ = nullptr;
    lumalink::platform::transport::ITransportFactory* transportFactory_ = nullptr;
    Tasks* tasks_ = nullptr;
    uint16_t* listenPort_ = nullptr;
    RenderingManager* renderingManager_ = nullptr;
    OutputFactory* outputFactory_ = nullptr;
    HardwareManager* hardwareManager_ = nullptr;
    SystemControlService* systemControlService_ = nullptr;
    EffectManager* effectManager_ = nullptr;
    PaletteCatalogStore* paletteCatalogStore_ = nullptr;
    SceneManager* sceneManager_ = nullptr;
    SceneApplicationService* sceneApplicationService_ = nullptr;
    PresetValueStore* presetValueStore_ = nullptr;
    IRuntimeControlSurface* runtimeControl_ = nullptr;
    lumalink::platform::MonotonicClock serverClock_{};
    std::unique_ptr<lumalink::http::server::FriendlyWebServer<lumalink::http::server::HttpServerBase>> server_{};
    std::unique_ptr<HttpRenderingReadService> renderingReadService_{};
    std::unique_ptr<HttpRenderingMutationService> renderingMutationService_{};
    std::unique_ptr<HttpRenderingReadController> renderingReadController_{};
    std::unique_ptr<HttpRenderingMutationController> renderingMutationController_{};
    std::unique_ptr<HttpOpenApiController> openApiController_{};
    std::unique_ptr<IHttpOpenApiAccessor> openApiAccessor_{};
    std::unique_ptr<HttpSystemController> systemController_{};
    std::unique_ptr<HttpCatalogController> catalogController_{};
    std::unique_ptr<HttpPresetController> presetController_{};
    std::unique_ptr<HttpSceneController> sceneController_{};
    bool taskRegistered_ = false;
    bool serverStarted_ = false;
    bool renderingRoutesRegistered_ = false;
    bool nonRenderingRoutesRegistered_ = false;
};

} // namespace lumalink