#include "modules/effects_core/EffectsCoreModule.h"

#include <utility>

#include "render/FillEffect.h"

namespace PicoLED
{

namespace FillParameters = Render::EffectParmeterHelper;

namespace
{

Render::EffectParameterDescriptor makeIntegerSliderParameter(std::string_view id, std::string_view displayName,
                                                             int32_t initialValue, int32_t minValue, int32_t maxValue)
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(id);
    descriptor.displayName = std::string(displayName);
    descriptor.valueType = Render::EffectParameterValueType::Integer;
    descriptor.controlType = Render::EffectParameterControlType::Slider;
    descriptor.initialValue = initialValue;
    descriptor.minValue = minValue;
    descriptor.maxValue = maxValue;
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

Render::EffectParameterDescriptor makeBackgroundModeParameter()
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(FillParameters::BackgroundModeParameterId);
    descriptor.displayName = "Background Mode";
    descriptor.valueType = Render::EffectParameterValueType::Enum;
    descriptor.controlType = Render::EffectParameterControlType::Radio;
    descriptor.initialValue = std::string(FillParameters::BackgroundModePaletteFill);
    descriptor.options = {
        Render::EffectParameterOption{std::string(FillParameters::BackgroundModeOff), "Off"},
        Render::EffectParameterOption{std::string(FillParameters::BackgroundModePaletteFill), "Palette Fill"},
        Render::EffectParameterOption{std::string(FillParameters::BackgroundModePaletteAccent), "Palette Accent"},
    };
    return descriptor;
}

Render::EffectParameterDescriptor makeWrapModeParameter()
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(FillParameters::WrapModeParameterId);
    descriptor.displayName = "Wrap Mode";
    descriptor.valueType = Render::EffectParameterValueType::Enum;
    descriptor.controlType = Render::EffectParameterControlType::Select;
    descriptor.initialValue = std::string(FillParameters::WrapModeCircular);
    descriptor.options = {
        Render::EffectParameterOption{std::string(FillParameters::WrapModeClamp), "Clamp"},
        Render::EffectParameterOption{std::string(FillParameters::WrapModeCircular), "Circular"},
        Render::EffectParameterOption{std::string(FillParameters::WrapModeMirror), "Mirror"},
        Render::EffectParameterOption{std::string(FillParameters::WrapModeHoldFirst), "Hold First"},
        Render::EffectParameterOption{std::string(FillParameters::WrapModeHoldLast), "Hold Last"},
        Render::EffectParameterOption{std::string(FillParameters::WrapModeBlackout), "Blackout"},
    };
    return descriptor;
}

Render::EffectParameterDescriptor makeBlendModeParameter()
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(FillParameters::BlendModeParameterId);
    descriptor.displayName = "Blend Mode";
    descriptor.valueType = Render::EffectParameterValueType::Enum;
    descriptor.controlType = Render::EffectParameterControlType::Select;
    descriptor.initialValue = std::string(FillParameters::BlendModeLinear);
    descriptor.options = {
        Render::EffectParameterOption{std::string(FillParameters::BlendModeLinear), "Linear"},
        Render::EffectParameterOption{std::string(FillParameters::BlendModeNearest), "Nearest"},
        Render::EffectParameterOption{std::string(FillParameters::BlendModeStep), "Step"},
        Render::EffectParameterOption{std::string(FillParameters::BlendModeHoldMidpoint), "Hold Midpoint"},
        Render::EffectParameterOption{std::string(FillParameters::BlendModeSmoothstep), "Smoothstep"},
        Render::EffectParameterOption{std::string(FillParameters::BlendModeCubic), "Cubic"},
        Render::EffectParameterOption{std::string(FillParameters::BlendModeCosine), "Cosine"},
        Render::EffectParameterOption{std::string(FillParameters::BlendModeGammaLinear), "Gamma Linear"},
        Render::EffectParameterOption{std::string(FillParameters::BlendModeDitheredLinear), "Dithered Linear"},
    };
    return descriptor;
}

} // namespace

EffectsCoreModule::EffectsCoreModule()
    : EffectModule(ModuleName, EffectModuleRegistrationPhase::Configure, 20, false, true)
{
}

bool EffectsCoreModule::registerEffects(EffectRegistrar& registrar)
{
    Render::EffectRegistration registration;
    registration.id = std::string(DefaultEffectId);
    registration.displayName = std::string(DefaultEffectDisplayName);
    registration.description =
        "Parameterized palette-fill fallback/default effect contributed by the built-in effects.core module";
    registration.tags = std::string(DefaultEffectTags);
    registration.palette.required = true;
    registration.palette.applicationMode = Render::EffectPaletteApplicationMode::BlendWithParameters;
    registration.palette.allowsPaletteSelection = true;
    registration.parameters = {
        makeIntegerSliderParameter(FillParameters::PhaseRateParameterId, "Phase Rate", 0, 0, 255),
        makeIntegerSliderParameter(FillParameters::TravelRateParameterId, "Travel Rate", 0, 0, 255),
        makeFloatSliderParameter(FillParameters::EdgeSoftnessParameterId, "Edge Softness", 0.15f, 0.0f, 1.0f),
        makeBackgroundModeParameter(),
        makeWrapModeParameter(),
        makeBlendModeParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::FillEffect>(); };
    return registrar.registerEffect(std::move(registration));
}

} // namespace PicoLED