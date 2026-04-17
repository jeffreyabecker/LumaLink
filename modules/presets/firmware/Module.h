#pragma once

#include <memory>

#include <LumaLinkHttp.h>

#include "module/Module.h"

namespace lumalink
{
class Logger;
class PresetValueStore;
} // namespace lumalink

namespace lumalink::module::http
{
class PresetController;

namespace openapi
{
class OpenApiBuilder;
}

} // namespace lumalink::module::http

namespace lumalink::module::presets
{

class Module : public lumalink::Module
{
  public:
    static constexpr std::string_view ModuleName = "presets";

    explicit Module(lumalink::Logger& logger);
    ~Module() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

  private:
    void refreshDependencies(ServiceRegistry& services);
    bool ensureRoutes();

    lumalink::Logger& logger_;
    lumalink::PresetValueStore* presetValueStore_ = nullptr;
    lumalink::http::server::WebServerConfig* httpConfig_ = nullptr;
    lumalink::module::http::openapi::OpenApiBuilder* openApiBuilder_ = nullptr;
    std::unique_ptr<lumalink::module::http::PresetController> presetController_{};
    bool routesRegistered_ = false;
};

} // namespace lumalink::module::presets