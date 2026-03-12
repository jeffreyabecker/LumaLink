#include "modules/effects_core/EffectsCoreModule.h"

#include "render/DefaultEffect.h"

namespace PicoLED
{

EffectsCoreModule::EffectsCoreModule()
    : EffectModule(ModuleName, EffectModuleRegistrationPhase::Configure, 20, false, true)
{
}

bool EffectsCoreModule::registerEffects(EffectRegistrar& registrar)
{
    Render::EffectRegistration registration;
    registration.id = std::string(DefaultEffectId);
    registration.displayName = std::string(DefaultEffectDisplayName);
    registration.description = "Palette-fill fallback/default effect contributed by the built-in effects.core module";
    registration.tags = std::string(DefaultEffectTags);
    registration.palette.required = true;
    registration.palette.applicationMode = Render::EffectPaletteApplicationMode::SampleOnly;
    registration.palette.allowsPaletteSelection = true;
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::DefaultEffect>(); };
    return registrar.registerEffect(std::move(registration));
}

} // namespace PicoLED