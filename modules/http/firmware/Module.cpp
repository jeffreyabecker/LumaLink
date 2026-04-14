#include "modules/http/firmware/Module.h"

#include <chrono>
#include <string>
#include <thread>

#include "modules/http/firmware/HttpBuild.h"
#include "Tasks.h"
#include "SystemControlService.h"
#include "RenderingManager.h"
#include "render/OutputFactory.h"
#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/RenderingController.h"
#include "modules/http/firmware/RenderingService.h"
#include "modules/http/firmware/SystemController.h"

#include "Logger.h"

#if LUMALINK_PLATFORM_ARDUINO
#include <FreeRTOS.h>
#include <task.h>
#endif

namespace lumalink::module::http
{

namespace
{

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

Module::Module() : lumalink::Module(ModuleName, false)
{
}

Module::~Module() = default;

bool Module::initialize(ServiceRegistry& services)
{
    captureDependencies(services);
    if (!ensureServer(services))
    {
        return false;
    }

    publishServices(services);
    return true;
}

bool Module::configure(ServiceRegistry& services)
{
    captureDependencies(services);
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
    captureDependencies(services);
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
        logger_->info("HTTP server bootstrap ready on port {} (module:{})", hasListenPort_ ? listenPort_ : 0U, std::string(ModuleName));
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

    if (transportFactory_ == nullptr || !hasListenPort_)
    {
        publishServices(services);
        return false;
    }

    std::unique_ptr<lumalink::platform::transport::IServer> transport = transportFactory_->createServer(listenPort_);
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

    captureDependencies(services);
    if (server_ == nullptr || systemControlService_ == nullptr)
    {
        return false;
    }

    auto* renderingManager = services.find<RenderingManager>(ServiceRegistry::RenderingManagerServiceTag);
    auto* outputFactory = services.find<OutputFactory>(ServiceRegistry::OutputFactoryServiceTag);
    if (renderingManager == nullptr || outputFactory == nullptr)
    {
        return false;
    }

    if (systemController_ == nullptr)
    {
        systemController_ = std::make_unique<SystemController>(*systemControlService_);
    }

    if (renderingService_ == nullptr)
    {
        renderingService_ = std::make_unique<RenderingService>(*renderingManager, *outputFactory);
    }

    if (renderingController_ == nullptr)
    {
        renderingController_ = std::make_unique<RenderingController>(*renderingService_);
    }

    openapi::OpenApiBuilder* openApiBuilder = nullptr;

    if constexpr (HttpOpenApiEnabled)
    {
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
    }

    if (!systemController_->setup(server_->cfg(), openApiBuilder) ||
        !renderingController_->setup(server_->cfg(), openApiBuilder))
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

void Module::captureDependencies(ServiceRegistry& services)
{
    if (logger_ == nullptr)
    {
        logger_ = services.find<lumalink::Logger>(ServiceRegistry::LoggerServiceTag);
    }

    if (transportFactory_ == nullptr)
    {
        transportFactory_ = services.find<lumalink::platform::transport::ITransportFactory>(
            ServiceRegistry::NetworkTransportFactoryServiceTag);
    }

    if (tasks_ == nullptr)
    {
        tasks_ = services.find<lumalink::Tasks>(ServiceRegistry::TasksServiceTag);
    }

    if (!hasListenPort_)
    {
        if (const auto* listenPort = services.find<uint16_t>(ServiceRegistry::HttpListenPortServiceTag))
        {
            listenPort_ = *listenPort;
            hasListenPort_ = true;
        }
    }

    if (systemControlService_ == nullptr)
    {
        systemControlService_ = services.find<SystemControlService>(ServiceRegistry::SystemControlServiceTag);
    }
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