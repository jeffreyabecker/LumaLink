#include "LumaLinkBuild.h"
#include "modules/http/firmware/Module.h"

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
#include "modules/http/firmware/CatalogController.h"
#include "modules/http/firmware/PresetController.h"
#include "modules/http/firmware/RenderingMutationController.h"
#include "modules/http/firmware/RenderingRoutes.h"
#include "modules/http/firmware/RenderingReadController.h"
#include "modules/http/firmware/RenderingServices.h"
#include "modules/http/firmware/SceneController.h"
#include "modules/http/firmware/SystemController.h"
#include "observability/Logger.h"
#include "platform/IRuntimeControlSurface.h"
#include "render/OutputFactory.h"

#if LUMALINK_PLATFORM_ARDUINO
#include <FreeRTOS.h>
#include <task.h>
#endif

namespace lumalink::module::http
{

namespace
{

constexpr uint16_t ModuleRank = 50;
constexpr std::string_view ServerTaskName = "http.server";
constexpr std::string_view ServerTaskOwner = "http";

#ifndef LUMALINK_HTTP_SERVER_TASK_STACK_SIZE
#define LUMALINK_HTTP_SERVER_TASK_STACK_SIZE (4096)
#endif
static constexpr uint32_t ServerTaskStackSize = LUMALINK_HTTP_SERVER_TASK_STACK_SIZE;

#ifndef LUMALINK_HTTP_SERVER_TASK_PRIORITY
#define LUMALINK_HTTP_SERVER_TASK_PRIORITY (2)
#endif
static constexpr uint32_t ServerTaskPriority = LUMALINK_HTTP_SERVER_TASK_PRIORITY;

void pauseServerLoop()
{
#if LUMALINK_PLATFORM_ARDUINO
    vTaskDelay(pdMS_TO_TICKS(10));
#elif LUMALINK_PLATFORM_NATIVE
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
#endif
}

} // namespace

Module::Module() : lumalink::Module(ModuleName, ModuleRank, false)
{
}

Module::~Module() = default;

bool Module::initialize(ServiceRegistry& services)
{
    refreshDependencies(services);
    if (!ensureServer(services))
    {
        return false;
    }

    publishServices(services);
    return true;
}

bool Module::configure(ServiceRegistry& services)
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

bool Module::start(ServiceRegistry& services)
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

void Module::shutdown(ServiceRegistry& services)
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

    server_.reset();
    renderingRoutesRegistered_ = false;
    nonRenderingRoutesRegistered_ = false;
    publishServices(services);
}

bool Module::ensureServer(ServiceRegistry& services)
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

bool Module::ensureRenderingRoutes(ServiceRegistry& services)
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
        renderingReadService_ = std::make_unique<RenderingReadService>(*renderingManager_, *outputFactory_);
    }

    if (renderingMutationService_ == nullptr)
    {
        renderingMutationService_ = std::make_unique<RenderingMutationService>(*renderingManager_);
    }

    if (renderingReadController_ == nullptr)
    {
        renderingReadController_ = std::make_unique<RenderingReadController>(*renderingReadService_);
    }

    if (renderingMutationController_ == nullptr)
    {
        renderingMutationController_ = std::make_unique<RenderingMutationController>(*renderingMutationService_);
    }

    if (!registerRenderingRoutes(*renderingReadController_, *renderingMutationController_, server_->cfg()))
    {
        return false;
    }

    renderingRoutesRegistered_ = true;
#if LUMALINK_ENABLE_HTTP_OPENAPI
    if (openApiBuilder_ == nullptr)
    {
        openApiBuilder_ = std::make_unique<openapi::OpenApiBuilder>();
        server_->use(lumalink::http::openapi::OpenApi(*openApiBuilder_));
    }

    if (renderingReadController_ != nullptr)
    {
        if (!renderingReadController_->registerOpenApi(openApiBuilder_.get()))
        {
            return false;
        }
    }

    if (renderingMutationController_ != nullptr)
    {
        if (!renderingMutationController_->registerOpenApi(openApiBuilder_.get()))
        {
            return false;
        }
    }
#endif
    return true;
}

bool Module::ensureNonRenderingRoutes(ServiceRegistry& services)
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
        systemController_ = std::make_unique<SystemController>(*systemControlService_);
    }

    if (catalogController_ == nullptr)
    {
        catalogController_ = std::make_unique<CatalogController>(*effectManager_, *paletteCatalogStore_);
    }

    if (presetController_ == nullptr)
    {
        presetController_ = std::make_unique<PresetController>(*presetValueStore_);
    }

    if (sceneController_ == nullptr)
    {
        sceneController_ = std::make_unique<SceneController>(*sceneManager_, *sceneApplicationService_);
    }

#if LUMALINK_ENABLE_HTTP_OPENAPI
    if (openApiBuilder_ == nullptr)
    {
        openApiBuilder_ = std::make_unique<openapi::OpenApiBuilder>();
    }
#endif

    if (!systemController_->setup(server_->cfg(),
#if LUMALINK_ENABLE_HTTP_OPENAPI
                                  openApiBuilder_.get()
#else
                                  nullptr
#endif
                                      ) ||
        !catalogController_->registerRoutes(server_->cfg()) ||
        !presetController_->setup(
            server_->cfg(),
#if LUMALINK_ENABLE_HTTP_OPENAPI
            openApiBuilder_.get()
#else
            nullptr
#endif
            ) ||
        !sceneController_->registerRoutes(server_->cfg()))
    {
        return false;
    }

#if LUMALINK_ENABLE_HTTP_OPENAPI
    // Let controllers register their OpenAPI fragments with the accessor.
    if (catalogController_ != nullptr)
    {
        if (!catalogController_->registerOpenApi(openApiBuilder_.get()))
        {
            return false;
        }
    }

    if (sceneController_ != nullptr)
    {
        if (!sceneController_->registerOpenApi(openApiBuilder_.get()))
        {
            return false;
        }
    }

#endif

    nonRenderingRoutesRegistered_ = true;
    return true;
}

bool Module::ensureServerTask()
{
    if (taskRegistered_)
    {
        return true;
    }

    if (tasks_ == nullptr)
    {
        return false;
    }

    if (tasks_->hasTask(ServerTaskName))
    {
        taskRegistered_ = true;
        return true;
    }

    taskRegistered_ = tasks_->registerTask(
        std::string(ServerTaskName), std::string(ServerTaskOwner), [this](lumalink::TaskContext& taskContext)
        { serviceServer(taskContext); }, ServerTaskStackSize, ServerTaskPriority, KernelTaskCore::Core0);
    return taskRegistered_;
}

void Module::refreshDependencies(ServiceRegistry& services)
{
    logger_ = services.find<lumalink::Logger>(ServiceRegistry::LoggerServiceTag);
    transportFactory_ = services.find<lumalink::platform::transport::ITransportFactory>(
        ServiceRegistry::NetworkTransportFactoryServiceTag);
    tasks_ = services.find<lumalink::Tasks>(ServiceRegistry::TasksServiceTag);
    listenPort_ = services.find<uint16_t>(ServiceRegistry::HttpListenPortServiceTag);
    renderingManager_ = services.find<lumalink::RenderingManager>(ServiceRegistry::RenderingManagerServiceTag);
    outputFactory_ = services.find<lumalink::OutputFactory>(ServiceRegistry::OutputFactoryServiceTag);
    hardwareManager_ = services.find<lumalink::HardwareManager>(ServiceRegistry::HardwareManagerServiceTag);
    systemControlService_ = services.find<SystemControlService>(ServiceRegistry::SystemControlServiceTag);
    effectManager_ = services.find<lumalink::EffectManager>(ServiceRegistry::EffectManagerServiceTag);
    paletteCatalogStore_ = services.find<lumalink::PaletteCatalogStore>(ServiceRegistry::PaletteCatalogStoreServiceTag);
    sceneManager_ = services.find<lumalink::SceneManager>(ServiceRegistry::SceneManagerServiceTag);
    sceneApplicationService_ =
        services.find<lumalink::SceneApplicationService>(ServiceRegistry::SceneApplicationServiceTag);
    presetValueStore_ = services.find<lumalink::PresetValueStore>(ServiceRegistry::PresetValueStoreServiceTag);
    runtimeControl_ = services.find<lumalink::IRuntimeControlSurface>(ServiceRegistry::RuntimeControlServiceTag);
}

void Module::publishServices(ServiceRegistry& services)
{
    services.set(ServiceRegistry::HttpServerServiceTag,
                 static_cast<lumalink::http::server::HttpServerBase*>(server_.get()));
    services.set(ServiceRegistry::HttpServerConfigServiceTag,
                 server_ == nullptr ? static_cast<lumalink::http::server::WebServerConfig*>(nullptr) : &server_->cfg());
    // Publish OpenAPI accessor service if available
    services.set(ServiceRegistry::HttpOpenApiAccessorServiceTag,
                 openApiBuilder_ == nullptr ? static_cast<openapi::OpenApiBuilder*>(nullptr) : openApiBuilder_.get());
}

void Module::serviceServer(lumalink::TaskContext& taskContext)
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

} // namespace lumalink::module::http