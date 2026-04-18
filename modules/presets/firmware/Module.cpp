#include "modules/presets/firmware/Module.h"

#include "ConfigurationManager.h"
#include "modules/effects_core/firmware/ServiceTags.h"
#include "modules/http/firmware/ServiceTags.h"
#include "modules/presets/firmware/PresetController.h"
#include "modules/presets/firmware/PresetValueStore.h"

namespace lumalink::module::presets
{

Module::Module(lumalink::Logger& logger) : lumalink::Module(ModuleName, false), logger_(logger)
{
    (void)logger_;
}

Module::~Module() = default;

bool Module::initialize(ServiceRegistry& services)
{
    services.registerService<lumalink::PresetValueStore, ConfigurationManager>(service_tags::PresetValueStore,
                                                                                {service_tags::ConfigurationManager});
    refreshDependencies(services);
    return true;
}

bool Module::configure(ServiceRegistry& services)
{
    refreshDependencies(services);
    return ensureRoutes();
}

void Module::shutdown(ServiceRegistry&)
{
    presetController_.reset();
    routesRegistered_ = false;
}

void Module::refreshDependencies(ServiceRegistry& services)
{
    presetValueStore_ = services.find<lumalink::PresetValueStore>(service_tags::PresetValueStore);
    httpConfig_ = services.find<lumalink::http::server::WebServerConfig>(service_tags::HttpServerConfig);
    openApiBuilder_ =
        services.find<lumalink::module::http::openapi::OpenApiBuilder>(service_tags::HttpOpenApi);
}

bool Module::ensureRoutes()
{
    if (routesRegistered_)
    {
        return true;
    }

    if (presetValueStore_ == nullptr || httpConfig_ == nullptr)
    {
        return false;
    }

    if (presetController_ == nullptr)
    {
        presetController_ = std::make_unique<lumalink::module::http::PresetController>(*presetValueStore_);
    }

    routesRegistered_ = presetController_->setup(*httpConfig_, openApiBuilder_);
    return routesRegistered_;
}

} // namespace lumalink::module::presets