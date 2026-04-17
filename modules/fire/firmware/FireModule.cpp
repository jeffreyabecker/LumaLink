#include "modules/fire/firmware/FireModule.h"

#include <cstdint>
#include <utility>

#include "modules/effects_core/firmware/EffectManager.h"
#include "modules/effects_core/firmware/PaletteCatalogStore.h"
#include "modules/fire/firmware/FireBrightnessOverlay.h"
#include "modules/fire/firmware/FireHeatFieldPalette.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink::fire
{

namespace
{

namespace json = lumalink::json;
namespace spec = json::spec;
namespace schema_meta = json::schema_meta;

template <json::fixed_string Key, typename ValueSpec, typename... Options>
using field = spec::field<Key, ValueSpec, Options...>;

template <int64_t MinValue, int64_t MaxValue>
using PaletteIntegerSpec = spec::integer<json::opts::min_max_value<MinValue, MaxValue, "palette parameter is out of range">>;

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

render::EffectRegistration makeFireBrightnessOverlayRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(FireModule::FireBrightnessOverlayEffectId);
    registration.displayName = std::string(FireModule::FireBrightnessOverlayEffectDisplayName);
    registration.description = "Fire-aware brightness overlay that consumes encoded hotspot metadata and falls back "
                               "to derived warm-brightness estimates when requested";
    registration.tags = std::string(FireModule::FireBrightnessOverlayEffectTags);
    registration.stageKind = render::EffectStageKind::Filter;
    registration.getJsonSchema = []() -> JsonDocument
    { return render::generateEffectParameterSchemaDocument<render::FireBrightnessOverlaySettingsPublicSpec>(); };
    registration.validateParameters = render::makeTypedParameterValidator<render::FireBrightnessOverlaySettingsPublic,
                                                                          render::FireBrightnessOverlaySettingsPublicSpec>();
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<render::FireBrightnessOverlay>(); };
    return registration;
}

 bool registerModuleEffect(EffectManager& effectManager, const std::string_view sourceModule,
                                        render::EffectRegistration registration)
{
    registration.sourceModule = std::string(sourceModule);
    return effectManager.registerEffect(std::move(registration));
}

} // namespace

FireModule::FireModule(lumalink::Logger& logger) : Module(ModuleName, false), logger_(logger)
{
    (void)logger_;
}

bool FireModule::configure(ServiceRegistry& services)
{
    EffectManager* effectManager = services.find<EffectManager>(ServiceRegistry::EffectManagerServiceTag);
    PaletteCatalogStore* paletteCatalogStore =
        services.find<PaletteCatalogStore>(ServiceRegistry::PaletteCatalogStoreServiceTag);

    if (effectManager == nullptr || paletteCatalogStore == nullptr)
    {
        return true;
    }

    return registerModuleEffect(*effectManager, name(), makeFireBrightnessOverlayRegistration()) &&
           paletteCatalogStore->registerPalette(
               std::string(FireHeatFieldPaletteId), std::string(FireHeatFieldPaletteDisplayName),
               render::generateEffectParameterSchemaDocument<FireHeatFieldPaletteParameterSpec>(),
               []() -> RuntimePaletteHandle { return std::make_unique<fire::FireHeatFieldPalette>(); },
               render::makeTypedParameterValidator<FireHeatFieldPaletteParameters, FireHeatFieldPaletteParameterSpec>());
}

} // namespace lumalink::fire
