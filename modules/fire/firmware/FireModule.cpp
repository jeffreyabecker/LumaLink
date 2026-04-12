#include "modules/fire/firmware/FireModule.h"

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

render::EffectParameterDescriptor makeIntegerNumericParameter(std::string_view id, std::string_view displayName,
                                                              int32_t initialValue, int32_t minValue, int32_t maxValue,
                                                              std::string_view unit = {})
{
    render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(id);
    descriptor.displayName = std::string(displayName);
    descriptor.valueType = render::EffectParameterValueType::Integer;
    descriptor.controlType = render::EffectParameterControlType::Numeric;
    descriptor.initialValue = initialValue;
    descriptor.minValue = minValue;
    descriptor.maxValue = maxValue;
    descriptor.unit = std::string(unit);
    return descriptor;
}

render::EffectParameterDescriptor makeFloatSliderParameter(std::string_view id, std::string_view displayName,
                                                           float initialValue, float minValue, float maxValue)
{
    render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(id);
    descriptor.displayName = std::string(displayName);
    descriptor.valueType = render::EffectParameterValueType::Float;
    descriptor.controlType = render::EffectParameterControlType::Slider;
    descriptor.initialValue = initialValue;
    descriptor.minValue = minValue;
    descriptor.maxValue = maxValue;
    return descriptor;
}

render::EffectParameterDescriptor makeHotspotSourceParameter()
{
    render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(HotspotSourceParameterId);
    descriptor.displayName = "Hotspot Source";
    descriptor.valueType = render::EffectParameterValueType::Enum;
    descriptor.controlType = render::EffectParameterControlType::Radio;
    descriptor.initialValue = std::string(HotspotSourceAuto);
    descriptor.options = {
        render::EffectParameterOption{std::string(HotspotSourceAuto), "Auto"},
        render::EffectParameterOption{std::string(HotspotSourceEncodedOnly), "Encoded Only"},
        render::EffectParameterOption{std::string(HotspotSourceDerivedOnly), "Derived Only"},
    };
    return descriptor;
}

render::EffectRegistration makeFireBrightnessOverlayRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(FireModule::FireBrightnessOverlayEffectId);
    registration.displayName = std::string(FireModule::FireBrightnessOverlayEffectDisplayName);
    registration.description = "Fire-aware brightness overlay that consumes encoded hotspot metadata and falls back "
                               "to derived warm-brightness estimates when requested";
    registration.tags = std::string(FireModule::FireBrightnessOverlayEffectTags);
    registration.stageKind = render::EffectStageKind::Filter;
    registration.parameters = {
        makeFloatSliderParameter(render::effects_helper::MinimumLevelParameterId, "Minimum Level", 0.125f, 0.0f, 1.0f),
        makeFloatSliderParameter(render::effects_helper::MaximumLevelParameterId, "Maximum Level", 1.0f, 0.0f, 1.0f),
        makeHotspotSourceParameter(),
    };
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

FireModule::FireModule() : Module(ModuleName, false)
{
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

    const std::vector<render::EffectParameterDescriptor> paletteParameters = {
        makeIntegerNumericParameter(PaletteResolutionParameterId, "Palette Resolution",
                                    static_cast<int32_t>(fire::FireHeatFieldPalette::DefaultPaletteResolution), 2,
                                    static_cast<int32_t>(lumalink::PaletteDomainMaxIndex)),
        makeIntegerNumericParameter(CoolingBiasParameterId, "Cooling Bias", DefaultCoolingBias, 0, 255),
        makeIntegerNumericParameter(FlareIntensityParameterId, "Flare Intensity", DefaultFlareIntensity, 0, 255),
        makeIntegerNumericParameter(PhaseRateParameterId, "Phase Rate", DefaultPhaseRate, 0, 255),
        makeIntegerNumericParameter(HotspotThresholdParameterId, "Hotspot Threshold", DefaultHotspotThreshold, 0, 255),
    };

    return registerModuleEffect(*effectManager, name(), makeFireBrightnessOverlayRegistration()) &&
           paletteCatalogStore->registerPalette(
               std::string(FireHeatFieldPaletteId), std::string(FireHeatFieldPaletteDisplayName), paletteParameters,
               []() -> RuntimePaletteHandle { return std::make_unique<fire::FireHeatFieldPalette>(); });
}

} // namespace lumalink::fire
