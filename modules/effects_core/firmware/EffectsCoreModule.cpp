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
#include "modules/effects_core/firmware/ServiceTags.h"

namespace lumalink::effects
{

namespace
{
struct EffectsRoutesBound
{
};

} // namespace

EffectsCoreModule::EffectsCoreModule(lumalink::Logger& logger) : Module(ModuleName, false)
{
    (void)logger;
}

EffectsCoreModule::~EffectsCoreModule() = default;

bool EffectsCoreModule::initialize(ServiceRegistry& services)
{
    publishOwnedServices(services);
    return true;
}

bool EffectsCoreModule::configure(ServiceRegistry& services)
{
    auto catalogManager = services.findRequired<CatalogManager>(service_tags::CatalogManager);
    if (!registerEffectsCoreCatalogEntries(catalogManager, ModuleName))
    {
        return false;
    }
    auto& httpConfig = services.findRequired<lumalink::http::server::WebServerConfig>(service_tags::HttpServerConfig);
    auto& catalogController =
        services.findRequired<module::http::CatalogController>(service_tags::EffectsCatalogController);
    auto& sceneController = services.findRequired<module::http::SceneController>(service_tags::EffectsSceneController);
    auto* openApiBuilder = services.find<module::http::openapi::OpenApiBuilder>(service_tags::HttpOpenApiAccessor);

    if (!catalogController.setup(httpConfig, openApiBuilder) || !sceneController.setup(httpConfig, openApiBuilder))
    {
        return false;
    }
    return true;
}

void EffectsCoreModule::shutdown(ServiceRegistry& services)
{
    (void)services;
}

void EffectsCoreModule::publishOwnedServices(ServiceRegistry& services)
{

    services.set(service_tags::CatalogManager,
                 std::function<std::shared_ptr<CatalogManager>(ServiceRegistry&)>{
                     [](ServiceRegistry& registry)
                     {
                         auto& configurationManager =
                             registry.findRequired<ConfigurationManager>(service_tags::ConfigurationManager);

                         auto catalogManager = std::make_shared<CatalogManager>(configurationManager);

                         return catalogManager;
                     }});

    services.set(service_tags::ICreateRenderingResources,
                 std::function<ICreateRenderingResources*(ServiceRegistry&)>{
                     [](ServiceRegistry& registry)
                     {
                         auto& catalogManager = registry.findRequired<CatalogManager>(service_tags::CatalogManager);
                         return static_cast<ICreateRenderingResources*>(&catalogManager);
                     }});

    services.set(service_tags::EffectsCatalogController,
                 std::function<std::shared_ptr<module::http::CatalogController>(ServiceRegistry&)>{
                     [](ServiceRegistry& registry)
                     {
                         auto& catalogManager = registry.findRequired<CatalogManager>(service_tags::CatalogManager);
                         return std::make_shared<module::http::CatalogController>(catalogManager);
                     }});

    services.set(service_tags::EffectsSceneController,
                 std::function<std::shared_ptr<module::http::SceneController>(ServiceRegistry&)>{
                     [](ServiceRegistry& registry)
                     {
                         auto& sceneManager = registry.findRequired<SceneManager>(service_tags::SceneManager);
                         auto& sceneApplicationService =
                             registry.findRequired<SceneApplicationService>(service_tags::SceneApplication);

                         return std::make_shared<module::http::SceneController>(sceneManager, sceneApplicationService);
                     }});
}

} // namespace lumalink::effects
