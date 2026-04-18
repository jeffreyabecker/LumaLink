#include "modules/http/firmware/Module.h"

#include <functional>
#include <memory>
#include <string>

#include <LumaLinkHttp.h>
#include <LumaLinkPlatform.h>

#include "ICreateRenderingResources.h"
#include "Logger.h"
#include "RenderingManager.h"
#include "SystemControlService.h"
#include "Tasks.h"
#include "module/ServiceRegistry.h"
#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/HttpBuild.h"
#include "modules/http/firmware/OpenApiBuilder.h"
#include "modules/http/firmware/RenderingController.h"
#include "modules/http/firmware/RenderingService.h"
#include "modules/http/firmware/SystemController.h"
#include "modules/http/firmware/ServiceTags.h"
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

using ServerType = lumalink::http::server::FriendlyWebServer<lumalink::http::server::HttpServerBase>;

// struct HttpModuleState
// {
//     bool taskRegistered = false;
//     bool serverStarted = false;
// };

// struct HttpRoutesBound
// {
// };

} // namespace

Module::Module(lumalink::Logger& logger) : lumalink::Module(ModuleName, false)
{
    (void)logger;
}

Module::~Module() = default;

bool Module::initialize(ServiceRegistry& services)
{
    publishServices(services);

    return true;
}

bool Module::configure(ServiceRegistry& services)
{

    auto& httpConfig = services.findRequired<lumalink::http::server::WebServerConfig>(service_tags::HttpServerConfig);
    auto& systemController = services.findRequired<SystemController>(service_tags::HttpSystemController);
    auto& renderingController = services.findRequired<RenderingController>(service_tags::HttpRenderingController);

    if constexpr (HttpOpenApiEnabled)
    {
        auto& openApiBuilder = services.findRequired<openapi::OpenApiBuilder>(service_tags::HttpOpenApiAccessor);
        if (!systemController.setup(httpConfig, &openApiBuilder) ||
            !renderingController.setup(httpConfig, &openApiBuilder))
        {
            return false;
        }
    }
    return true;
}

bool Module::start(ServiceRegistry& services)
{

    auto& tasks = services.findRequired<lumalink::Tasks>(service_tags::Tasks);

    if (tasks.hasTask(ServerTaskName))
    {
        return true;
    }
    auto* server = &services.findRequired<lumalink::http::server::HttpServerBase>(service_tags::HttpServer);

    return tasks.registerTask(
        std::string(ServerTaskName), std::string(ServerTaskOwner), [this, server](lumalink::TaskContext& taskContext)
        { serviceServer(taskContext, *server); }, ServerTaskStackSize, ServerTaskPriority, KernelTaskCore::Core0);

    server->begin();

    if (auto* logger = services.find<lumalink::Logger>(service_tags::Logger))
    {
        logger->info("HTTP server bootstrap ready at {} on port {} (module:{})", server->localAddress(),
                     server->localPort(), std::string(ModuleName));
    }

    return true;
}

void Module::shutdown(ServiceRegistry& services)
{

    auto* server = services.find<lumalink::http::server::HttpServerBase>(service_tags::HttpServer);
    if (server != nullptr)
    {
        server->end();
    }
}

void Module::publishServices(ServiceRegistry& services)
{

    services.set(service_tags::HttpClock,
                 std::function<std::shared_ptr<lumalink::platform::MonotonicClock>(ServiceRegistry&)>{
                     [](ServiceRegistry&) { return std::make_shared<lumalink::platform::MonotonicClock>(); }});

    services.set(service_tags::HttpServer,
                 std::function<std::shared_ptr<ServerType>(ServiceRegistry&)>{
                     [](ServiceRegistry& registry)
                     {
                         auto& transportFactory =
                             registry.findRequired<lumalink::platform::transport::ITransportFactory>(
                                 service_tags::NetworkTransportFactory);
                         const uint16_t listenPort = registry.findRequired<uint16_t>(service_tags::HttpListenPort);
                         auto& clock =
                             registry.findRequired<lumalink::platform::MonotonicClock>(service_tags::HttpClock);

                         std::unique_ptr<lumalink::platform::transport::IServer> transport =
                             transportFactory.createServer(listenPort);
                         if (transport == nullptr)
                         {
                             return std::shared_ptr<ServerType>{};
                         }

                         auto server = std::make_shared<ServerType>(std::move(transport));
                         server->setClock(clock);
                         return server;
                     }});

    services.set(service_tags::HttpServer,
                 std::function<lumalink::http::server::HttpServerBase*(ServiceRegistry&)>{
                     [](ServiceRegistry& registry)
                     {
                         auto& server = registry.findRequired<ServerType>(service_tags::HttpServer);
                         return static_cast<lumalink::http::server::HttpServerBase*>(&server);
                     }});

    services.set(service_tags::HttpServerConfig,
                 std::function<lumalink::http::server::WebServerConfig*(ServiceRegistry&)>{
                     [](ServiceRegistry& registry)
                     {
                         auto& server = registry.findRequired<ServerType>(service_tags::HttpServer);
                         return &server.cfg();
                     }});

    services.set(service_tags::HttpSystemController,
                 std::function<std::shared_ptr<SystemController>(ServiceRegistry&)>{
                     [](ServiceRegistry& registry)
                     {
                         auto& systemControlService =
                             registry.findRequired<SystemControlService>(service_tags::SystemControl);
                         return std::make_shared<SystemController>(systemControlService);
                     }});

    services.set(service_tags::HttpRenderingService,
                 std::function<std::shared_ptr<RenderingService>(ServiceRegistry&)>{
                     [](ServiceRegistry& registry)
                     {
                         auto& renderingManager =
                             registry.findRequired<RenderingManager>(service_tags::RenderingManager);
                         auto& renderingResources =
                             registry.findRequired<ICreateRenderingResources>(service_tags::ICreateRenderingResources);

                         return std::make_shared<RenderingService>(renderingManager, renderingResources);
                     }});

    services.set(service_tags::HttpRenderingController,
                 std::function<std::shared_ptr<RenderingController>(ServiceRegistry&)>{
                     [](ServiceRegistry& registry)
                     {
                         auto& renderingService =
                             registry.findRequired<RenderingService>(service_tags::HttpRenderingService);
                         return std::make_shared<RenderingController>(renderingService);
                     }});
    if constexpr (HttpOpenApiEnabled)
    {
        services.set(
            service_tags::HttpOpenApi,
            std::function<std::shared_ptr<openapi::OpenApiBuilder>(ServiceRegistry&)>{
                [](ServiceRegistry& registry)
                {
                    if constexpr (!HttpOpenApiEnabled)
                    {
                        return std::shared_ptr<openapi::OpenApiBuilder>{};
                    }

                    auto& server = registry.findRequired<ServerType>(service_tags::HttpServer);

                    auto openApiBuilder = std::make_shared<openapi::OpenApiBuilder>();
                    server.cfg()
                        .on<lumalink::http::handlers::GetRequest>(
                            "/api/openapi.json",
                            WithoutParams{[&registry](HttpRequestContext& context) -> HandlerResult
                                          {
                                              (void)context;

                                              auto* builder =
                                                  registry.find<openapi::OpenApiBuilder>(service_tags::HttpOpenApi);
                                              if (builder == nullptr)
                                              {
                                                  return HandlerResult::responseResult(
                                                      lumalink::http::response::StringResponse::create(
                                                          lumalink::http::core::HttpStatus::NotFound(),
                                                          std::string_view{"text/plain"},
                                                          std::string{"OpenAPI document not available"}));
                                              }

                                              const std::string_view document = builder->getOpenApiDocument();
                                              return HandlerResult::responseResult(
                                                  lumalink::http::response::StringResponse::create(
                                                      lumalink::http::core::HttpStatus::Ok(),
                                                      std::string_view{"application/json"}, std::string(document)));
                                          }})
                        .allowMethods("GET");

                    return openApiBuilder;
                }});

        services.set(service_tags::HttpOpenApiAccessor,
                     std::function<openapi::OpenApiBuilder*(ServiceRegistry&)>{
                         [](ServiceRegistry& registry)
                         { return &registry.findRequired<openapi::OpenApiBuilder>(service_tags::HttpOpenApi); }});
    }
}

void Module::serviceServer(lumalink::TaskContext& taskContext, lumalink::http::server::HttpServerBase& server)
{
    while (!taskContext.stopRequested())
    {
        server.handleClient();
        taskContext.yield();
    }
}

} // namespace lumalink::module::http
