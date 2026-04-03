#include "modules/web_frontend/firmware/WebFrontendModule.h"

#include "platform/HttpServerAdvancedCompat.h"

namespace PicoLED
{

namespace
{

constexpr uint16_t WebFrontendModuleRank = 12;

} // namespace

WebFrontendModule::WebFrontendModule() : Module(ModuleName, WebFrontendModuleRank, false)
{
}

WebFrontendModule::~WebFrontendModule() = default;

bool WebFrontendModule::initialize(ServiceRegistry& services)
{
    filesystem_ = services.find<IFileSystem>(ServiceRegistry::FileSystemServiceTag);
    server_ = services.find<HttpServer>(ServiceRegistry::HttpServerServiceTag);
    return true;
}

bool WebFrontendModule::configure(ServiceRegistry& services)
{
    if (configured_)
    {
        return true;
    }

    if (filesystem_ == nullptr)
    {
        filesystem_ = services.find<IFileSystem>(ServiceRegistry::FileSystemServiceTag);
    }

    if (server_ == nullptr)
    {
        server_ = services.find<HttpServer>(ServiceRegistry::HttpServerServiceTag);
    }

    configured_ = configureStaticServing();
    return configured_;
}

bool WebFrontendModule::start(ServiceRegistry&)
{
    return true;
}

void WebFrontendModule::shutdown(ServiceRegistry&)
{
}

bool WebFrontendModule::configureStaticServing()
{
    if (filesystem_ == nullptr || server_ == nullptr)
    {
        return false;
    }

    auto* webServer = dynamic_cast<FriendlyHttpServer*>(server_);
    if (webServer == nullptr)
    {
        return false;
    }

    webServer->use(HttpServerAdvanced::StaticFiles(*filesystem_,
                                                   [](HttpServerAdvanced::StaticFilesBuilder& builder)
                                                   {
                                                       builder.setRequestPathPrefixes("/", "/api/");
                                                       builder.setFilesystemContentRoot("/www");
                                                   }));

    return true;
}

} // namespace PicoLED