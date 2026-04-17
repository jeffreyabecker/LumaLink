#include "modules/effects_core/firmware/EffectsCoreModule.h"

#include "ConfigurationManager.h"
#include "RenderingManager.h"
#include "module/ServiceRegistry.h"
#include "modules/effects_core/firmware/CatalogManager.h"
#include "modules/effects_core/firmware/EffectsCoreRegistrations.h"
#include "modules/effects_core/firmware/api/CatalogController.h"
#include "modules/effects_core/firmware/api/SceneController.h"
#include "modules/effects_core/firmware/scenes/SceneApplicationService.h"
#include "modules/effects_core/firmware/scenes/SceneManager.h"

namespace lumalink::effects
{

EffectsCoreModule::EffectsCoreModule(lumalink::Logger& logger) : Module(ModuleName, false), logger_(logger)
{
}

EffectsCoreModule::~EffectsCoreModule() = default;

bool EffectsCoreModule::initialize(ServiceRegistry& services)
{
    if (catalogManager_ == nullptr)
    {
        auto* configurationManager =
            services.find<ConfigurationManager>(ServiceRegistry::ConfigurationManagerServiceTag);
        if (configurationManager == nullptr)
        {
            return false;
        }

        catalogManager_ = std::make_unique<CatalogManager>(*configurationManager);
    }

    publishOwnedServices(services);
    return true;
}

bool EffectsCoreModule::configure(ServiceRegistry& services)
{
    if (!initialize(services))
    {
        return false;
    }

    if (catalogManager_ == nullptr)
    {
        return false;
    }

    publishOwnedServices(services);

    if (!registerEffectsCoreCatalogEntries(*catalogManager_, name()))
    {
        return false;
    }

    if (routesRegistered_)
    {
        return true;
    }

    auto* httpConfig =
        services.find<lumalink::http::server::WebServerConfig>(ServiceRegistry::HttpServerConfigServiceTag);
    auto* renderingManager = services.find<RenderingManager>(ServiceRegistry::RenderingManagerServiceTag);
    auto* sceneManager = services.find<SceneManager>(ServiceRegistry::SceneManagerServiceTag);
    auto* sceneApplicationService = services.find<SceneApplicationService>(ServiceRegistry::SceneApplicationServiceTag);
    auto* openApiBuilder =
        services.find<module::http::openapi::OpenApiBuilder>(ServiceRegistry::HttpOpenApiAccessorServiceTag);

    if (httpConfig == nullptr || renderingManager == nullptr || sceneManager == nullptr ||
        sceneApplicationService == nullptr)
    {
        return false;
    }

    renderingManager->bindEffectManager(*catalogManager_);
    sceneApplicationService->bindEffectManager(*catalogManager_);

    if (catalogController_ == nullptr)
    {
        catalogController_ = std::make_unique<module::http::CatalogController>(*catalogManager_);
    }

    if (sceneController_ == nullptr)
    {
        sceneController_ = std::make_unique<module::http::SceneController>(*sceneManager, *sceneApplicationService);
    }

    routesRegistered_ =
        catalogController_->setup(*httpConfig, openApiBuilder) && sceneController_->setup(*httpConfig, openApiBuilder);
    return routesRegistered_;
}

void EffectsCoreModule::shutdown(ServiceRegistry&)
{
    sceneController_.reset();
    catalogController_.reset();
    routesRegistered_ = false;
}

void EffectsCoreModule::publishOwnedServices(ServiceRegistry& services) const
{
    // Register CatalogManager for consolidated effect and palette catalog management
    services.set(ServiceRegistry::CatalogManagerServiceTag, catalogManager_.get());
    services.set(ServiceRegistry::ICreateRenderingResourcesServiceTag, catalogManager_.get());
}

} // namespace lumalink::effects
