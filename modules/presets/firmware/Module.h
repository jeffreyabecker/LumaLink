#pragma once

#include <cstdint>
#include <memory>

#include <LumaLinkHttp.h>
#include <LumaLinkPlatform.h>

#include "module/Module.h"
#include "modules/http/firmware/OpenApiBuilder.h"



namespace lumalink::module::http
{
class RenderingService;
class RenderingController;

class SystemController;
class CatalogController;
class PresetController;
class SceneController;

class Module : public lumalink::Module
{
  public:
    static constexpr std::string_view ModuleName = "presets";

    Module();
    ~Module() override;

    bool initialize(ServiceRegistry& services) override{}
    bool configure(ServiceRegistry& services) override{
    
      auto configManager = services.find<lumalink::ConfigurationManager>(ServiceRegistry::ConfigManagerServiceTag);
      if(configManager == nullptr)
      {
        return false;
      }
      presetValueStore_ = std::make_unique<PresetValueStore>(*configManager);
      services.set(ServiceRegistry::PresetValueStoreServiceTag, *presetValueStore_);

      auto server = services.find<lumalink::http::server::FriendlyWebServer<lumalink::http::server::HttpServerBase>>(ServiceRegistry::HttpServerServiceTag);
      if (server == nullptr)      {
        return false;
      }
      else{
        presetController_ = std::make_unique<PresetController>(*presetValueStore_);
        presetController_->setup(server->cfg(), nullptr);
      }      
      auto openApiBuilder = services.find<lumalink::module::http::OpenApiBuilder>(ServiceRegistry::HttpOpenApiAccessorServiceTag);
      if(openApiBuilder != nullptr)
      {
        presetController_->setup(*openApiBuilder);
      }

    }
    bool start(ServiceRegistry& services) override{}
    void shutdown(ServiceRegistry& services) override{}

  private:
  
    std::unique_ptr<PresetValueStore> presetValueStore_{};
    std::unique_ptr<PresetController> presetController_{};

     

;
};

} // namespace lumalink::module::http