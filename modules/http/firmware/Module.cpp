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
#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/PresetController.h"
#include "modules/http/firmware/RenderingController.h"
#include "modules/http/firmware/RenderingService.h"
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

    if (!ensureRoutes(services))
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

    if (!ensureRoutes(services))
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

    renderingController_.reset();
    renderingService_.reset();
    presetController_.reset();
    catalogController_.reset();
    sceneController_.reset();
    systemController_.reset();

    server_.reset();
    routesRegistered_ = false;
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

bool Module::ensureRoutes(ServiceRegistry& services)
{
    if (routesRegistered_)
    {
        return true;
    }

    refreshDependencies(services);
    if (server_ == nullptr || renderingManager_ == nullptr || outputFactory_ == nullptr ||
        hardwareManager_ == nullptr || systemControlService_ == nullptr || effectManager_ == nullptr ||
        paletteCatalogStore_ == nullptr || sceneManager_ == nullptr || sceneApplicationService_ == nullptr ||
        presetValueStore_ == nullptr)
    {
        return false;
    }

    if (renderingService_ == nullptr)
    {
        renderingService_ = std::make_unique<RenderingService>(*renderingManager_, *outputFactory_);
    }

    if (renderingController_ == nullptr)
    {
        renderingController_ = std::make_unique<RenderingController>(*renderingService_);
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

    openapi::OpenApiBuilder* openApiBuilder = nullptr;

#if LUMALINK_ENABLE_HTTP_OPENAPI
    if (openApiBuilder_ == nullptr)
    {
        openApiBuilder_ = std::make_unique<openapi::OpenApiBuilder>();
        server_->cfg()
            .on<lumalink::http::handlers::GetRequest>(
                "/api/openapi.json",
                WithoutParams{
                    [this](HttpRequestContext& context) -> HandlerResult
                    {
                        (void)context;
                        if (openApiBuilder_ == nullptr)
                        {
                            return HandlerResult::responseResult(lumalink::http::response::StringResponse::create(
                                lumalink::http::core::HttpStatus::NotFound(), std::string_view{"text/plain"},
                                std::string{"OpenAPI document not available"}));
                        }

                        const std::string_view document = openApiBuilder_->getOpenApiDocument();
                        return HandlerResult::responseResult(lumalink::http::response::StringResponse::create(
                            lumalink::http::core::HttpStatus::Ok(), std::string_view{"application/json"},
                            std::string(document)));
                    }})
            .allowMethods("GET");
    }

    openApiBuilder = openApiBuilder_.get();
#endif

    if (!renderingController_->setup(server_->cfg(), openApiBuilder) ||
        !systemController_->setup(server_->cfg(), openApiBuilder) ||
        !catalogController_->setup(server_->cfg(), openApiBuilder) ||
        !presetController_->setup(server_->cfg(), openApiBuilder) ||
        !sceneController_->setup(server_->cfg(), openApiBuilder))
    {
        return false;
    }

    routesRegistered_ = true;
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

        taskContext.yield();
    }
}

} // namespace lumalink::module::http