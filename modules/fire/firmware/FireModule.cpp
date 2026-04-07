#include "modules/fire/firmware/FireModule.h"

#include <utility>

#include "kernel/EffectManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "modules/fire/firmware/FireBrightnessOverlay.h"
#include "modules/fire/firmware/FireHeatFieldPalette.h"
#include "render/RuntimePaletteTypes.h"

namespace LumaLink::Fire
{

namespace
{

Render::EffectParameterDescriptor makeIntegerNumericParameter(std::string_view id, std::string_view displayName,
                                                              int32_t initialValue, int32_t minValue, int32_t maxValue,
                                                              std::string_view unit = {})
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(id);
    descriptor.displayName = std::string(displayName);
    descriptor.valueType = Render::EffectParameterValueType::Integer;
    descriptor.controlType = Render::EffectParameterControlType::Numeric;
    descriptor.initialValue = initialValue;
    descriptor.minValue = minValue;
    descriptor.maxValue = maxValue;
    descriptor.unit = std::string(unit);
    return descriptor;
}

Render::EffectParameterDescriptor makeFloatSliderParameter(std::string_view id, std::string_view displayName,
                                                           float initialValue, float minValue, float maxValue)
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(id);
    descriptor.displayName = std::string(displayName);
    descriptor.valueType = Render::EffectParameterValueType::Float;
    descriptor.controlType = Render::EffectParameterControlType::Slider;
    descriptor.initialValue = initialValue;
    descriptor.minValue = minValue;
    descriptor.maxValue = maxValue;
    return descriptor;
}

Render::EffectParameterDescriptor makeHotspotSourceParameter()
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(HotspotSourceParameterId);
    descriptor.displayName = "Hotspot Source";
    descriptor.valueType = Render::EffectParameterValueType::Enum;
    descriptor.controlType = Render::EffectParameterControlType::Radio;
    descriptor.initialValue = std::string(HotspotSourceAuto);
    descriptor.options = {
        Render::EffectParameterOption{std::string(HotspotSourceAuto), "Auto"},
        Render::EffectParameterOption{std::string(HotspotSourceEncodedOnly), "Encoded Only"},
        Render::EffectParameterOption{std::string(HotspotSourceDerivedOnly), "Derived Only"},
    };
    return descriptor;
}

Render::EffectRegistration makeFireBrightnessOverlayRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(FireModule::FireBrightnessOverlayEffectId);
    registration.displayName = std::string(FireModule::FireBrightnessOverlayEffectDisplayName);
    registration.description = "Fire-aware brightness overlay that consumes encoded hotspot metadata and falls back "
                               "to derived warm-brightness estimates when requested";
    registration.tags = std::string(FireModule::FireBrightnessOverlayEffectTags);
    registration.stageKind = Render::EffectStageKind::Filter;
    registration.parameters = {
        makeFloatSliderParameter(Render::EffectsHelper::MinimumLevelParameterId, "Minimum Level", 0.125f, 0.0f, 1.0f),
        makeFloatSliderParameter(Render::EffectsHelper::MaximumLevelParameterId, "Maximum Level", 1.0f, 0.0f, 1.0f),
        makeHotspotSourceParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::FireBrightnessOverlay>(); };
    return registration;
}

[[nodiscard]] bool registerModuleEffect(EffectManager& effectManager, const std::string_view sourceModule,
                                        Render::EffectRegistration registration)
{
    registration.sourceModule = std::string(sourceModule);
    return effectManager.registerEffect(std::move(registration));
}

} // namespace

FireModule::FireModule() : Module(ModuleName, 20, false)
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

    const std::vector<Render::EffectParameterDescriptor> paletteParameters = {
        makeIntegerNumericParameter(PaletteResolutionParameterId, "Palette Resolution",
                                    static_cast<int32_t>(Fire::FireHeatFieldPalette::DefaultPaletteResolution), 2,
                                    static_cast<int32_t>(LumaLink::PaletteDomainMaxIndex)),
        makeIntegerNumericParameter(CoolingBiasParameterId, "Cooling Bias", DefaultCoolingBias, 0, 255),
        makeIntegerNumericParameter(FlareIntensityParameterId, "Flare Intensity", DefaultFlareIntensity, 0, 255),
        makeIntegerNumericParameter(PhaseRateParameterId, "Phase Rate", DefaultPhaseRate, 0, 255),
        makeIntegerNumericParameter(HotspotThresholdParameterId, "Hotspot Threshold", DefaultHotspotThreshold, 0, 255),
    };

    return registerModuleEffect(*effectManager, name(), makeFireBrightnessOverlayRegistration()) &&
           paletteCatalogStore->registerPalette(
               std::string(FireHeatFieldPaletteId), std::string(FireHeatFieldPaletteDisplayName), paletteParameters,
               []() -> RuntimePaletteHandle { return std::make_unique<Fire::FireHeatFieldPalette>(); });
}

} // namespace LumaLink::Fire
