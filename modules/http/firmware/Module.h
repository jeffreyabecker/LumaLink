#pragma once

#include <cstdint>
#include <memory>

#include <LumaLinkHttp.h>
#include <LumaLinkPlatform.h>

#include "module/Module.h"
#include "modules/http/firmware/OpenApiAccessor.h"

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

} // namespace lumalink

namespace lumalink::module::http
{
class RenderingReadService;
class RenderingMutationService;
class RenderingReadController;
class RenderingMutationController;

class SystemController;
class CatalogController;
class PresetController;
class SceneController;
class SystemControlService;

class Module : public lumalink::Module
{
  public:
    static constexpr std::string_view ModuleName = "http";

    Module();
    ~Module() override;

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
    void serviceServer(lumalink::TaskContext& taskContext);

    lumalink::Logger* logger_ = nullptr;
    lumalink::platform::transport::ITransportFactory* transportFactory_ = nullptr;
    lumalink::Tasks* tasks_ = nullptr;
    uint16_t* listenPort_ = nullptr;
    lumalink::RenderingManager* renderingManager_ = nullptr;
    lumalink::OutputFactory* outputFactory_ = nullptr;
    lumalink::HardwareManager* hardwareManager_ = nullptr;
    SystemControlService* systemControlService_ = nullptr;
    lumalink::EffectManager* effectManager_ = nullptr;
    lumalink::PaletteCatalogStore* paletteCatalogStore_ = nullptr;
    lumalink::SceneManager* sceneManager_ = nullptr;
    lumalink::SceneApplicationService* sceneApplicationService_ = nullptr;
    lumalink::PresetValueStore* presetValueStore_ = nullptr;
    lumalink::IRuntimeControlSurface* runtimeControl_ = nullptr;
    lumalink::platform::MonotonicClock serverClock_{};
    std::unique_ptr<lumalink::http::server::FriendlyWebServer<lumalink::http::server::HttpServerBase>> server_{};
    std::unique_ptr<RenderingReadService> renderingReadService_{};
    std::unique_ptr<RenderingMutationService> renderingMutationService_{};
    std::unique_ptr<RenderingReadController> renderingReadController_{};
    std::unique_ptr<RenderingMutationController> renderingMutationController_{};
    std::unique_ptr<openapi::OpenApiBuilder> openApiBuilder_{};
    std::unique_ptr<SystemController> systemController_{};
    std::unique_ptr<CatalogController> catalogController_{};
    std::unique_ptr<PresetController> presetController_{};
    std::unique_ptr<SceneController> sceneController_{};
    bool taskRegistered_ = false;
    bool serverStarted_ = false;
    bool renderingRoutesRegistered_ = false;
    bool nonRenderingRoutesRegistered_ = false;
};

} // namespace lumalink::module::http