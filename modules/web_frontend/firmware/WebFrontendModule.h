#pragma once

#include "module/Module.h"
#include "platform/IFileSystem.h"
#include "platform/IHttpServer.h"

namespace PicoLED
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

    IFileSystem* filesystem_ = nullptr;
    HttpServer* server_ = nullptr;
    bool configured_ = false;
};

} // namespace PicoLED