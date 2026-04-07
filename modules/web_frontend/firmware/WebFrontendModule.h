#pragma once

#include <LumaLinkHttp.h>
#include <LumaLinkPlatform.h>

#include "module/Module.h"

namespace lumalink
{

class WebFrontendModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "web_frontend";

    WebFrontendModule();
    ~WebFrontendModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    bool start(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

  private:
    [[nodiscard]] bool configureStaticServing();

    lumalink::platform::filesystem::IFileSystem* filesystem_ = nullptr;
    lumalink::http::server::HttpServerBase* server_ = nullptr;
    bool configured_ = false;
};

} // namespace lumalink