#pragma once

#include <LumaLinkHttp.h>
#include <LumaLinkPlatform.h>

#include "Logger.h"
#include "module/Module.h"

namespace lumalink
{

class WebFrontendModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "web_frontend";

    explicit WebFrontendModule(Logger logger);
    ~WebFrontendModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    bool start(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

  private:
    bool configureStaticServing();

    Logger logger_;
    lumalink::platform::filesystem::IFileSystem* filesystem_ = nullptr;
    lumalink::http::server::HttpServerBase* server_ = nullptr;
    bool configured_ = false;
};

} // namespace lumalink