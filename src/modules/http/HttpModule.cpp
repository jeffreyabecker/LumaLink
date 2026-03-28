#include "modules/http/HttpModule.h"

#include <HttpServerAdvanced.h>

#include <memory>
#include <string>
#include <string_view>

#include "observability/Logger.h"
#include "platform/ITransportFactory.h"

namespace PicoLED
{

namespace
{

constexpr uint16_t DefaultHttpPort = 80;
constexpr uint16_t HttpModuleRank = 10;

} // namespace

HttpModule::HttpModule() : Module(ModuleName, HttpModuleRank, false)
{
}

HttpModule::~HttpModule() = default;

bool HttpModule::initialize(ServiceRegistry& services)
{
    filesystem_ = services.find<IFileSystem>(ServiceRegistry::FileSystemServiceTag);
    logger_ = services.find<Logger>(ServiceRegistry::LoggerServiceTag);
    transportFactory_ = services.find<ITransportFactory>(ServiceRegistry::HttpTransportFactoryServiceTag);
    return true;
}

bool HttpModule::configure(ServiceRegistry& services)
{
    if (server_ != nullptr)
    {
        publishServices(services);
        return true;
    }

    if (transportFactory_ == nullptr)
    {
        transportFactory_ = services.find<ITransportFactory>(ServiceRegistry::HttpTransportFactoryServiceTag);
    }

    if (transportFactory_ == nullptr)
    {
        return false;
    }

    std::unique_ptr<HttpServerAdvanced::IServer> listener = transportFactory_->createServer(DefaultHttpPort);
    if (listener == nullptr)
    {
        if (logger_ != nullptr)
        {
            logger_->warn("HTTP module could not create transport listener",
                          std::string("module:") + std::string(ModuleName));
        }
        return false;
    }

    auto server = std::make_unique<FriendlyHttpServer>(std::move(listener));
    if (!server)
    {
        return false;
    }

    server_ = std::move(server);
    publishServices(services);

    if (!configureRoutes())
    {
        server_.reset();
        return false;
    }

    return true;
}

bool HttpModule::start(ServiceRegistry& services)
{
    publishServices(services);

    if (server_ == nullptr || started_)
    {
        return true;
    }

    server_->begin();
    started_ = true;

    if (logger_ != nullptr)
    {
        logger_->info("HTTP module listener started", std::string("module:") + std::string(ModuleName));
    }

    return true;
}

void HttpModule::shutdown(ServiceRegistry& services)
{
    publishServices(services);

    if (server_ == nullptr || !started_)
    {
        return;
    }

    server_->end();
    started_ = false;
}

void HttpModule::run()
{
    if (server_ == nullptr || !started_)
    {
        return;
    }

    server_->handleClient();
}

bool HttpModule::configureRoutes()
{
    auto* webServer = dynamic_cast<FriendlyHttpServer*>(server_.get());
    if (webServer == nullptr)
    {
        return false;
    }

    if (filesystem_ == nullptr)
    {
        return false;
    }

    webServer->use(HttpServerAdvanced::StaticFiles(*filesystem_,
                                                   [](HttpServerAdvanced::StaticFilesBuilder& builder)
                                                   {
                                                       builder.setRequestPathPrefixes("/", "/api/");
                                                       builder.setFilesystemContentRoot("/www");
                                                   }));

    HttpServerAdvanced::WebServerConfig& config = webServer->cfg();
    const HttpServerAdvanced::GetRequest::InvocationWithoutParams healthHandler =
        [](HttpServerAdvanced::HttpContext&) -> HttpServerAdvanced::IHttpHandler::HandlerResult
    {
        return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
            HttpServerAdvanced::HttpStatus::Ok(), std::string_view{"text/plain"}, std::string_view{"ok"}));
    };
    config.on<HttpServerAdvanced::GetRequest>("/api/health", healthHandler);

    const HttpServerAdvanced::GetRequest::InvocationWithoutParams rootHandler =
        [](HttpServerAdvanced::HttpContext&) -> HttpServerAdvanced::IHttpHandler::HandlerResult
    {
        return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
            HttpServerAdvanced::HttpStatus::Ok(), std::string_view{"text/plain"},
            std::string_view{"PicoLED HTTP module online"}));
    };
    config.on<HttpServerAdvanced::GetRequest>("/api/", rootHandler);

    const HttpServerAdvanced::IHttpHandler::InvocationCallback notFoundHandler =
        [](HttpServerAdvanced::HttpContext&) -> HttpServerAdvanced::IHttpHandler::HandlerResult
    {
        return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
            HttpServerAdvanced::HttpStatus::NotFound(), std::string_view{"text/plain"}, std::string_view{"Not Found"}));
    };
    config.onNotFound(notFoundHandler);
    return true;
}

void HttpModule::publishServices(ServiceRegistry& services)
{
    services.set(ServiceRegistry::HttpServerServiceTag, server_.get());

    auto* webServer = dynamic_cast<FriendlyHttpServer*>(server_.get());
    if (webServer != nullptr)
    {
        services.set(ServiceRegistry::HttpServerConfigServiceTag, &webServer->cfg());
    }
}

} // namespace PicoLED