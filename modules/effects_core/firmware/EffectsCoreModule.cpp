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
#include <algorithm>
#include <HttpBuild.h>

namespace lumalink::effects
{

namespace
{
struct EffectsRoutesBound
{
};

bool abortConfigurationFailure(ServiceRegistry& services, const std::string_view detail)
{
    if (auto* runtime = services.find<IRuntime>(service_tags::Runtime))
    {
        std::string reason = "Effects core module configuration failed: ";
        reason.append(detail.data(), detail.size());
        runtime->abort(reason);
    }

    return false;
}

} // namespace

EffectsCoreModule::EffectsCoreModule(lumalink::Logger& logger) : Module(ModuleName, false)
{
    (void)logger;
}

EffectsCoreModule::~EffectsCoreModule() = default;

bool EffectsCoreModule::initialize(ServiceRegistry& services)
{
    services.registerService<CatalogManager, ConfigurationManager>(service_tags::CatalogManager,
                                                                   {service_tags::ConfigurationManager});

    auto previousRenderingResources =
        services.findShared<ICreateRenderingResources>(service_tags::ICreateRenderingResources);

    services.set(service_tags::ICreateRenderingResources,
                 std::function<ICreateRenderingResources*(ServiceRegistry&)>{
                     [previousRenderingResources = std::move(previousRenderingResources)](ServiceRegistry& registry)
                     {
                         auto& catalogManager = registry.findRequired<CatalogManager>(service_tags::CatalogManager);

                         if (previousRenderingResources != nullptr)
                         {
                             for (const OutputTypeDescriptor* descriptor : previousRenderingResources->descriptors())
                             {
                                 if (descriptor == nullptr)
                                 {
                                     continue;
                                 }

                                 auto* adoptedDescriptor = const_cast<OutputTypeDescriptor*>(descriptor);
                                 if (!catalogManager.registerOutputType(*adoptedDescriptor) &&
                                     catalogManager.findOutputDescriptor(adoptedDescriptor->type()) == nullptr)
                                 {
                                     return static_cast<ICreateRenderingResources*>(nullptr);
                                 }
                             }
                         }

                         return static_cast<ICreateRenderingResources*>(&catalogManager);
                     }});
    services.registerService<module::http::CatalogController, CatalogManager>(service_tags::EffectsCatalogController,
                                                                              {service_tags::CatalogManager});

    services.registerService<module::http::SceneController, SceneManager, SceneApplicationService>(
        service_tags::EffectsSceneController, {service_tags::SceneManager, service_tags::SceneApplication});

    services.registerService<SceneManager, ConfigurationManager>(service_tags::SceneManager,
                                                                 {service_tags::ConfigurationManager});
    services.registerService<SceneApplicationService, SceneManager, RenderingManager, IRuntime>(
        service_tags::SceneApplication,
        {service_tags::SceneManager, service_tags::RenderingManager, service_tags::Runtime});
    return true;
}

bool EffectsCoreModule::configure(ServiceRegistry& services)
{
    auto& catalogManager = services.findRequired<CatalogManager>(service_tags::CatalogManager);
    if (!registerEffectsCoreCatalogEntries(catalogManager, ModuleName))
    {
        return abortConfigurationFailure(services, "catalog registration");
    }

    auto& httpConfig = services.findRequired<lumalink::http::server::WebServerConfig>(service_tags::HttpServerConfig);
    auto& catalogController =
        services.findRequired<module::http::CatalogController>(service_tags::EffectsCatalogController);
    auto& sceneController = services.findRequired<module::http::SceneController>(service_tags::EffectsSceneController);

    if (!catalogController.setupHttp(httpConfig))
    {
        return abortConfigurationFailure(services, "catalog HTTP route registration");
    }

    if (!sceneController.setupHttp(httpConfig))
    {
        return abortConfigurationFailure(services, "scene HTTP route registration");
    }

    if constexpr (HttpOpenApiEnabled)
    {
        auto& openApiBuilder = services.findRequired<module::http::openapi::OpenApiBuilder>(service_tags::HttpOpenApi);

        if (!catalogController.setupOpenApi(openApiBuilder))
        {
            return abortConfigurationFailure(services, "catalog OpenAPI registration");
        }

        if (!sceneController.setupOpenApi(openApiBuilder))
        {
            return abortConfigurationFailure(services, "scene OpenAPI registration");
        }
    }

    return true;
}

void EffectsCoreModule::shutdown(ServiceRegistry& services)
{
    (void)services;
}

} // namespace lumalink::effects
