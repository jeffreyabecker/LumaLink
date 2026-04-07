#include "modules/web_frontend/firmware/WebFrontendModule.h"

#include <optional>
#include <string>
#include <string_view>

#include <LumaLinkHttp.h>

namespace lumalink
{

namespace
{

constexpr uint16_t WebFrontendModuleRank = 12;

bool shouldServeSpaFallback(std::string_view requestPath)
{
    const std::size_t queryIndex = requestPath.find('?');
    if (queryIndex != std::string_view::npos)
    {
        requestPath = requestPath.substr(0, queryIndex);
    }

    if (requestPath.empty() || requestPath == "/")
    {
        return true;
    }

    if (requestPath.starts_with("/api/") || requestPath.starts_with("/ws/"))
    {
        return false;
    }

    const std::size_t lastSlash = requestPath.find_last_of('/');
    const std::size_t lastDot = requestPath.find_last_of('.');
    return lastDot == std::string_view::npos || (lastSlash != std::string_view::npos && lastDot < lastSlash);
}

} // namespace

WebFrontendModule::WebFrontendModule() : Module(ModuleName, WebFrontendModuleRank, false)
{
}

WebFrontendModule::~WebFrontendModule() = default;

bool WebFrontendModule::initialize(ServiceRegistry& services)
{
    filesystem_ = services.find<lumalink::platform::filesystem::IFileSystem>(ServiceRegistry::FileSystemServiceTag);
    server_ = services.find<lumalink::http::server::HttpServerBase>(ServiceRegistry::HttpServerServiceTag);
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
        filesystem_ =
            services.find<lumalink::platform::filesystem::IFileSystem>(ServiceRegistry::FileSystemServiceTag);
    }

    if (server_ == nullptr)
    {
        server_ = services.find<lumalink::http::server::HttpServerBase>(ServiceRegistry::HttpServerServiceTag);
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

    auto* webServer =
        dynamic_cast<lumalink::http::server::FriendlyWebServer<lumalink::http::server::HttpServerBase>*>(server_);
    if (webServer == nullptr)
    {
        return false;
    }

    webServer->use(lumalink::http::staticfiles::StaticFiles(
        *filesystem_,
        [](lumalink::http::staticfiles::StaticFilesBuilder& builder)
        {
            builder.setRequestPathPrefixes("/", "/api/");
            builder.setFilesystemContentRoot("/www");
            builder.onNotFound(
                [](lumalink::http::core::HttpRequestContext& context) -> std::optional<std::string>
                {
                    if (shouldServeSpaFallback(context.urlView()))
                    {
                        return std::string("/index.html");
                    }

                    return std::nullopt;
                });
        }));

    return true;
}

} // namespace lumalink