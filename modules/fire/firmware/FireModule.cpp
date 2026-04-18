#include "modules/fire/firmware/FireModule.h"

#include <cstdint>
#include <string>
#include <utility>

#include "IRuntime.h"
#include "modules/effects_core/firmware/CatalogManager.h"
#include "modules/effects_core/firmware/ServiceTags.h"
#include "modules/fire/firmware/FireBrightnessOverlay.h"
#include "modules/fire/firmware/FireHeatFieldPalette.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink::fire
{

namespace
{

bool abortForMissingDependency(ServiceRegistry& services,
                               const std::string_view moduleName,
                               const std::string_view dependency)
{
    auto* runtime = services.find<IRuntime>(service_tags::Runtime);
    if (runtime != nullptr)
    {
        std::string reason = "Module ";
        reason.append(moduleName.data(), moduleName.size());
        reason += " missing required dependency: ";
        reason.append(dependency.data(), dependency.size());
        runtime->abort(reason);
    }

    return false;
}

namespace json = lumalink::json;
namespace spec = json::spec;
namespace schema_meta = json::schema_meta;

template <json::fixed_string Key, typename ValueSpec, typename... Options>
using field = spec::field<Key, ValueSpec, Options...>;

template <int64_t MinValue, int64_t MaxValue>
using PaletteIntegerSpec =
    spec::integer<json::opts::min_max_value<MinValue, MaxValue, "palette parameter is out of range">>;

using FireHeatFieldPaletteParameterSpec = spec::object<
    field<"palette_resolution", PaletteIntegerSpec<2, static_cast<int64_t>(lumalink::PaletteDomainMaxIndex)>,
          schema_meta::title<"Palette Resolution">>,
    field<"cooling_bias", PaletteIntegerSpec<0, 255>, schema_meta::title<"Cooling Bias">>,
    field<"flare_intensity", PaletteIntegerSpec<0, 255>, schema_meta::title<"Flare Intensity">>,
    field<"phase_rate", PaletteIntegerSpec<0, 255>, schema_meta::title<"Phase Rate">>,
    field<"hotspot_threshold", PaletteIntegerSpec<0, 255>, schema_meta::title<"Hotspot Threshold">>>;

struct FireHeatFieldPaletteParameters
{
    int32_t palette_resolution = 0;
    int32_t cooling_bias = 0;
    int32_t flare_intensity = 0;
    int32_t phase_rate = 0;
    int32_t hotspot_threshold = 0;
};

lumalink::effects::EffectRegistration makeFireBrightnessOverlayRegistration()
{
    lumalink::effects::EffectRegistration registration;
    registration.id = std::string(FireModule::FireBrightnessOverlayEffectId);
    registration.displayName = std::string(FireModule::FireBrightnessOverlayEffectDisplayName);
    registration.description = "Fire-aware brightness overlay that consumes encoded hotspot metadata and falls back "
                               "to derived warm-brightness estimates when requested";
    registration.tags = std::string(FireModule::FireBrightnessOverlayEffectTags);
    registration.stageKind = lumalink::effects::EffectStageKind::Filter;
    registration.getJsonSchema = []() -> JsonDocument
    { return lumalink::effects::generateEffectParameterSchemaDocument<render::FireBrightnessOverlaySettingsPublicSpec>(); };
    registration.validateParameters =
        lumalink::effects::makeTypedParameterValidator<render::FireBrightnessOverlaySettingsPublic,
                                                       render::FireBrightnessOverlaySettingsPublicSpec>();
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<render::FireBrightnessOverlay>(); };
    return registration;
}

bool registerModuleEffect(lumalink::effects::CatalogManager& catalogManager, const std::string_view sourceModule,
                          lumalink::effects::EffectRegistration registration)
{
    registration.sourceModule = std::string(sourceModule);
    return catalogManager.registerEffect(std::move(registration));
}

} // namespace

FireModule::FireModule(lumalink::Logger& logger) : Module(ModuleName, false), logger_(logger)
{
    (void)logger_;
}

bool FireModule::configure(ServiceRegistry& services)
{
    auto* catalogManager = services.find<lumalink::effects::CatalogManager>(service_tags::CatalogManager);

    if (catalogManager == nullptr)
    {
        return abortForMissingDependency(services, ModuleName, service_tags::CatalogManager);
    }

    return registerModuleEffect(*catalogManager, name(), makeFireBrightnessOverlayRegistration()) &&
           catalogManager->registerPalette(
               std::string(FireHeatFieldPaletteId), std::string(FireHeatFieldPaletteDisplayName),
               lumalink::effects::generateEffectParameterSchemaDocument<FireHeatFieldPaletteParameterSpec>(),
               []() -> RuntimePaletteHandle { return std::make_unique<fire::FireHeatFieldPalette>(); },
               lumalink::effects::makeTypedParameterValidator<FireHeatFieldPaletteParameters,
                                                              FireHeatFieldPaletteParameterSpec>());
}

} // namespace lumalink::fire
