#include "modules/effects_core/firmware/EffectsCoreModule.h"

#include "ConfigurationManager.h"
#include "RenderingManager.h"
#include "module/ServiceRegistry.h"
#include "modules/effects_core/firmware/CatalogManager.h"
#include "modules/effects_core/firmware/EffectsCoreRegistrations.h"
#include "modules/http/firmware/ServiceTags.h"
#include "modules/effects_core/firmware/api/CatalogController.h"
#include "modules/effects_core/firmware/api/SceneController.h"
#include "modules/effects_core/firmware/scenes/SceneApplicationService.h"
#include "modules/effects_core/firmware/scenes/SceneManager.h"
#include "modules/effects_core/firmware/ServiceTags.h"
#include <HttpBuild.h>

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

    if (!catalogController.setupHttp(httpConfig) || !sceneController.setupHttp(httpConfig))
    {
        return false;
    }
    if constexpr (HttpOpenApiEnabled)
    {
        auto& openApiBuilder =
            services.findRequired<module::http::openapi::OpenApiBuilder>(service_tags::HttpOpenApi);
        if (!catalogController.setupOpenApi(openApiBuilder) || !sceneController.setupOpenApi(openApiBuilder))
        {
            return false;
        }
    }


    return true;
}

void EffectsCoreModule::shutdown(ServiceRegistry& services)
{
    (void)services;
}

void EffectsCoreModule::publishOwnedServices(ServiceRegistry& services)
{
    services.registerService<CatalogManager, ConfigurationManager>(service_tags::CatalogManager,
                                                                   {service_tags::ConfigurationManager});

    services.set(service_tags::ICreateRenderingResources,
                 std::function<ICreateRenderingResources*(ServiceRegistry&)>{
                     [](ServiceRegistry& registry)
                     {
                         auto& catalogManager = registry.findRequired<CatalogManager>(service_tags::CatalogManager);
                         return static_cast<ICreateRenderingResources*>(&catalogManager);
                     }});

    services.registerService<module::http::CatalogController, CatalogManager>(
        service_tags::EffectsCatalogController, {service_tags::CatalogManager});

    services.registerService<module::http::SceneController, SceneManager, SceneApplicationService>(
        service_tags::EffectsSceneController, {service_tags::SceneManager, service_tags::SceneApplication});

    services.registerService<SceneManager, ConfigurationManager>(service_tags::SceneManager,
                                                                 {service_tags::ConfigurationManager});

    services.set(service_tags::SceneApplication,
                 std::function<std::shared_ptr<SceneApplicationService>(ServiceRegistry&)>{
                     [](ServiceRegistry& registry)
                     {
                         auto& sceneManager = registry.findRequired<SceneManager>(service_tags::SceneManager);
                         auto& renderingResources =
                             registry.findRequired<ICreateRenderingResources>(service_tags::ICreateRenderingResources);
                         auto& renderingManager = registry.findRequired<RenderingManager>(service_tags::RenderingManager);
                         auto& runtime = registry.findRequired<IRuntime>(service_tags::Runtime);

       
                         return std::make_shared<SceneApplicationService>(sceneManager, renderingResources,
                                                                          renderingManager, runtime);
                     }});
}

} // namespace lumalink::effects
