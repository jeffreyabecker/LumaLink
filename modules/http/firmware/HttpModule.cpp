#include "LumaLinkBuild.h"
#include "modules/http/firmware/HttpModule.h"

#include <chrono>
#include <string>
#include <thread>

#include "kernel/Tasks.h"
#include "kernel/EffectManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "kernel/PresetValueStore.h"
#include "kernel/RenderingManager.h"
#include "kernel/SceneApplicationService.h"
#include "kernel/SceneManager.h"
#include "kernel/SystemControlService.h"
#include "modules/http/firmware/HttpCatalogController.h"
#include "modules/http/firmware/HttpOpenApiController.h"
#include "modules/http/firmware/HttpOpenApiAccessorImpl.h"
#include "modules/http/firmware/HttpPresetController.h"
#include "modules/http/firmware/HttpRenderingMutationController.h"
#include "modules/http/firmware/HttpRenderingRoutes.h"
#include "modules/http/firmware/HttpRenderingReadController.h"
#include "modules/http/firmware/HttpSceneController.h"
#include "modules/http/firmware/HttpRenderingServices.h"
#include "modules/http/firmware/HttpSystemController.h"
#include "observability/Logger.h"
#include "platform/IRuntimeControlSurface.h"
#include "render/OutputFactory.h"

#if LUMALINK_PLATFORM_ARDUINO
#include <FreeRTOS.h>
#include <task.h>
#endif

namespace lumalink
{

namespace
{

constexpr uint16_t HttpModuleRank = 50;
constexpr std::string_view HttpServerTaskName = "http.server";
constexpr std::string_view HttpServerTaskOwner = "http";

#ifndef LUMALINK_HTTP_SERVER_TASK_STACK_SIZE
#define LUMALINK_HTTP_SERVER_TASK_STACK_SIZE (4096)
#endif
static constexpr uint32_t HttpServerTaskStackSize = LUMALINK_HTTP_SERVER_TASK_STACK_SIZE;

#ifndef LUMALINK_HTTP_SERVER_TASK_PRIORITY
#define LUMALINK_HTTP_SERVER_TASK_PRIORITY (2)
#endif
static constexpr uint32_t HttpServerTaskPriority = LUMALINK_HTTP_SERVER_TASK_PRIORITY;

void pauseServerLoop()
{
#if LUMALINK_PLATFORM_ARDUINO
    vTaskDelay(pdMS_TO_TICKS(10));
#elif LUMALINK_PLATFORM_NATIVE
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
#endif
}

} // namespace

HttpModule::HttpModule() : Module(ModuleName, HttpModuleRank, false)
{
}

HttpModule::~HttpModule() = default;

bool HttpModule::initialize(ServiceRegistry& services)
{
    refreshDependencies(services);
    if (!ensureServer(services))
    {
        return false;
    }

    publishServices(services);
    return true;
}

bool HttpModule::configure(ServiceRegistry& services)
{
    refreshDependencies(services);
    if (!ensureServer(services))
    {
        return false;
    }

    if (!ensureRenderingRoutes(services))
    {
        return false;
    }

    if (!ensureNonRenderingRoutes(services))
    {
        return false;
    }

    publishServices(services);
    return true;
}

bool HttpModule::start(ServiceRegistry& services)
{
    refreshDependencies(services);
    if (!ensureServer(services))
    {
        return false;
    }

    if (!ensureServerTask())
    {
        return false;
    }

    if (!serverStarted_)
    {
        server_->begin();
        serverStarted_ = true;
    }

    publishServices(services);

    if (logger_ != nullptr)
    {
        logger_->info(std::string("HTTP server bootstrap ready on port ") +
                          std::to_string(listenPort_ == nullptr ? 0U : *listenPort_),
                      std::string("module:") + std::string(ModuleName));
    }

    return true;
}

void HttpModule::shutdown(ServiceRegistry& services)
{
    if (serverStarted_ && server_ != nullptr)
    {
        server_->end();
        serverStarted_ = false;
    }

    renderingMutationController_.reset();
    renderingReadController_.reset();
    renderingMutationService_.reset();
    renderingReadService_.reset();
    presetController_.reset();
    catalogController_.reset();
    sceneController_.reset();
    systemController_.reset();
    openApiController_.reset();
    server_.reset();
    renderingRoutesRegistered_ = false;
    nonRenderingRoutesRegistered_ = false;
    publishServices(services);
}

bool HttpModule::ensureServer(ServiceRegistry& services)
{
    if (server_ != nullptr)
    {
        publishServices(services);
        return true;
    }

    if (transportFactory_ == nullptr || listenPort_ == nullptr)
    {
        publishServices(services);
        return false;
    }

    std::unique_ptr<lumalink::platform::transport::IServer> transport = transportFactory_->createServer(*listenPort_);
    if (transport == nullptr)
    {
        publishServices(services);
        return false;
    }

    server_ = std::make_unique<lumalink::http::server::FriendlyWebServer<lumalink::http::server::HttpServerBase>>(
        std::move(transport));
    server_->setClock(serverClock_);
    publishServices(services);
    return true;
}

bool HttpModule::ensureRenderingRoutes(ServiceRegistry& services)
{
    if (renderingRoutesRegistered_)
    {
        return true;
    }

    refreshDependencies(services);
    if (renderingManager_ == nullptr || outputFactory_ == nullptr || server_ == nullptr)
    {
        return false;
    }

    if (renderingReadService_ == nullptr)
    {
        renderingReadService_ = std::make_unique<HttpRenderingReadService>(*renderingManager_, *outputFactory_);
    }

    if (renderingMutationService_ == nullptr)
    {
        renderingMutationService_ = std::make_unique<HttpRenderingMutationService>(*renderingManager_);
    }

    if (renderingReadController_ == nullptr)
    {
        renderingReadController_ = std::make_unique<HttpRenderingReadController>(*renderingReadService_);
    }

    if (renderingMutationController_ == nullptr)
    {
        renderingMutationController_ = std::make_unique<HttpRenderingMutationController>(*renderingMutationService_);
    }

    if (!registerRenderingHttpRoutes(*renderingReadController_, *renderingMutationController_, server_->cfg()))
    {
        return false;
    }

    renderingRoutesRegistered_ = true;
#if LUMALINK_ENABLE_HTTP_OPENAPI
    if (openApiAccessor_ == nullptr)
    {
        openApiAccessor_ = std::make_unique<HttpOpenApiAccessorImpl>();
    }

    if (renderingReadController_ != nullptr)
    {
        if (!renderingReadController_->registerOpenApi(openApiAccessor_.get()))
        {
            return false;
        }
    }

    if (renderingMutationController_ != nullptr)
    {
        if (!renderingMutationController_->registerOpenApi(openApiAccessor_.get()))
        {
            return false;
        }
    }
#endif
    return true;
}

bool HttpModule::ensureNonRenderingRoutes(ServiceRegistry& services)
{
    if (nonRenderingRoutesRegistered_)
    {
        return true;
    }

    refreshDependencies(services);
    if (server_ == nullptr || renderingManager_ == nullptr || hardwareManager_ == nullptr ||
        systemControlService_ == nullptr || effectManager_ == nullptr || paletteCatalogStore_ == nullptr ||
        sceneManager_ == nullptr || sceneApplicationService_ == nullptr || presetValueStore_ == nullptr)
    {
        return false;
    }

    if (systemController_ == nullptr)
    {
        systemController_ = std::make_unique<HttpSystemController>(*systemControlService_);
    }

    if (catalogController_ == nullptr)
    {
        catalogController_ = std::make_unique<HttpCatalogController>(*effectManager_, *paletteCatalogStore_);
    }

    if (presetController_ == nullptr)
    {
        presetController_ = std::make_unique<HttpPresetController>(*presetValueStore_);
    }

    if (sceneController_ == nullptr)
    {
        sceneController_ = std::make_unique<HttpSceneController>(*sceneManager_, *sceneApplicationService_);
    }

    if (!systemController_->registerRoutes(server_->cfg()) || !catalogController_->registerRoutes(server_->cfg()) ||
        !presetController_->registerRoutes(server_->cfg()) || !sceneController_->registerRoutes(server_->cfg()))
    {
        return false;
    }

#if LUMALINK_ENABLE_HTTP_OPENAPI
    if (openApiAccessor_ == nullptr)
    {
        openApiAccessor_ = std::make_unique<HttpOpenApiAccessorImpl>();
    }

    if (openApiController_ == nullptr)
    {
        openApiController_ = std::make_unique<HttpOpenApiController>(openApiAccessor_.get());
    }

    // Let controllers register their OpenAPI fragments with the accessor.
    if (catalogController_ != nullptr)
    {
        if (!catalogController_->registerOpenApi(openApiAccessor_.get()))
        {
            return false;
        }
    }

    if (presetController_ != nullptr)
    {
        if (!presetController_->registerOpenApi(openApiAccessor_.get()))
        {
            return false;
        }
    }

    if (sceneController_ != nullptr)
    {
        if (!sceneController_->registerOpenApi(openApiAccessor_.get()))
        {
            return false;
        }
    }

    if (systemController_ != nullptr)
    {
        if (!systemController_->registerOpenApi(openApiAccessor_.get()))
        {
            return false;
        }
    }

    if (!openApiController_->registerRoutes(server_->cfg()))
    {
        return false;
    }
#endif

    nonRenderingRoutesRegistered_ = true;
    return true;
}

bool HttpModule::ensureServerTask()
{
    if (taskRegistered_)
    {
        return true;
    }

    if (tasks_ == nullptr)
    {
        return false;
    }

    if (tasks_->hasTask(HttpServerTaskName))
    {
        taskRegistered_ = true;
        return true;
    }

    taskRegistered_ = tasks_->registerTask(
        std::string(HttpServerTaskName), std::string(HttpServerTaskOwner), [this](TaskContext& taskContext)
        { serviceServer(taskContext); }, HttpServerTaskStackSize, HttpServerTaskPriority, KernelTaskCore::Core0);
    return taskRegistered_;
}

void HttpModule::refreshDependencies(ServiceRegistry& services)
{
    logger_ = services.find<Logger>(ServiceRegistry::LoggerServiceTag);
    transportFactory_ = services.find<lumalink::platform::transport::ITransportFactory>(
        ServiceRegistry::NetworkTransportFactoryServiceTag);
    tasks_ = services.find<Tasks>(ServiceRegistry::TasksServiceTag);
    listenPort_ = services.find<uint16_t>(ServiceRegistry::HttpListenPortServiceTag);
    renderingManager_ = services.find<RenderingManager>(ServiceRegistry::RenderingManagerServiceTag);
    outputFactory_ = services.find<OutputFactory>(ServiceRegistry::OutputFactoryServiceTag);
    hardwareManager_ = services.find<HardwareManager>(ServiceRegistry::HardwareManagerServiceTag);
    systemControlService_ = services.find<SystemControlService>(ServiceRegistry::SystemControlServiceTag);
    effectManager_ = services.find<EffectManager>(ServiceRegistry::EffectManagerServiceTag);
    paletteCatalogStore_ = services.find<PaletteCatalogStore>(ServiceRegistry::PaletteCatalogStoreServiceTag);
    sceneManager_ = services.find<SceneManager>(ServiceRegistry::SceneManagerServiceTag);
    sceneApplicationService_ = services.find<SceneApplicationService>(ServiceRegistry::SceneApplicationServiceTag);
    presetValueStore_ = services.find<PresetValueStore>(ServiceRegistry::PresetValueStoreServiceTag);
    runtimeControl_ = services.find<IRuntimeControlSurface>(ServiceRegistry::RuntimeControlServiceTag);
}

void HttpModule::publishServices(ServiceRegistry& services)
{
    services.set(ServiceRegistry::HttpServerServiceTag,
                 static_cast<lumalink::http::server::HttpServerBase*>(server_.get()));
    services.set(ServiceRegistry::HttpServerConfigServiceTag,
                 server_ == nullptr ? static_cast<lumalink::http::server::WebServerConfig*>(nullptr) : &server_->cfg());
    // Publish OpenAPI accessor service if available
    services.set(ServiceRegistry::HttpOpenApiAccessorServiceTag,
                 openApiAccessor_ == nullptr ? static_cast<IHttpOpenApiAccessor*>(nullptr) : openApiAccessor_.get());
}

void HttpModule::serviceServer(TaskContext& taskContext)
{
    while (!taskContext.stopRequested())
    {
        if (server_ != nullptr)
        {
            server_->handleClient();
        }

        pauseServerLoop();
    }
}

} // namespace lumalink