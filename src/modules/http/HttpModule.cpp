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

} // namespace

HttpModule::HttpModule() : Module(ModuleName)
{
}

HttpModule::~HttpModule() = default;

bool HttpModule::initialize(ServiceRegistry& services)
{
    transportFactory_ = services.find<ITransportFactory>(ServiceRegistry::HttpTransportFactoryServiceTag);
    logger_ = services.find<Logger>(ServiceRegistry::LoggerServiceTag);
    return transportFactory_ != nullptr;
}

bool HttpModule::configure(ServiceRegistry& services)
{
    (void)services;

    if (started_)
    {
        return true;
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

    auto server = std::make_unique<HttpServerAdvanced::FriendlyWebServer<HttpServerAdvanced::HttpServerBase>>(
        std::move(listener));
    if (!server)
    {
        return false;
    }

    server_ = std::move(server);
    if (!configureRoutes())
    {
        server_.reset();
        return false;
    }

    server_->begin();
    started_ = true;

    if (logger_ != nullptr)
    {
        logger_->info("HTTP module listener started", std::string("module:") + std::string(ModuleName));
    }

    return true;
}

void HttpModule::run()
{
    if (server_ == nullptr)
    {
        return;
    }

    server_->handleClient();
}

bool HttpModule::configureRoutes()
{
    auto* webServer =
        dynamic_cast<HttpServerAdvanced::FriendlyWebServer<HttpServerAdvanced::HttpServerBase>*>(server_.get());
    if (webServer == nullptr)
    {
        return false;
    }

    HttpServerAdvanced::WebServerConfig& config = webServer->cfg();
    const HttpServerAdvanced::GetRequest::InvocationWithoutParams healthHandler =
        [](HttpServerAdvanced::HttpContext&) -> HttpServerAdvanced::IHttpHandler::HandlerResult
    {
        return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
            HttpServerAdvanced::HttpStatus::Ok(), std::string_view{"text/plain"}, std::string_view{"ok"}));
    };
    config.on<HttpServerAdvanced::GetRequest>("/health", healthHandler);

    const HttpServerAdvanced::GetRequest::InvocationWithoutParams rootHandler =
        [](HttpServerAdvanced::HttpContext&) -> HttpServerAdvanced::IHttpHandler::HandlerResult
    {
        return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
            HttpServerAdvanced::HttpStatus::Ok(), std::string_view{"text/plain"},
            std::string_view{"PicoLED HTTP module online"}));
    };
    config.on<HttpServerAdvanced::GetRequest>("/", rootHandler);

    const HttpServerAdvanced::IHttpHandler::InvocationCallback notFoundHandler =
        [](HttpServerAdvanced::HttpContext&) -> HttpServerAdvanced::IHttpHandler::HandlerResult
    {
        return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
            HttpServerAdvanced::HttpStatus::NotFound(), std::string_view{"text/plain"}, std::string_view{"Not Found"}));
    };
    config.onNotFound(notFoundHandler);
    return true;
}

} // namespace PicoLED