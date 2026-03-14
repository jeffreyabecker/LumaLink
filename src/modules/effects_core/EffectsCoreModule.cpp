#include "modules/effects_core/EffectsCoreModule.h"

#include <utility>

#include "modules/effects_core/BlinkEffect.h"
#include "modules/effects_core/ColorloopEffect.h"
#include "modules/effects_core/FadeEffect.h"
#include "modules/effects_core/IntensityOverlayEffect.h"
#include "modules/effects_core/SweepEffect.h"
#include "modules/effects_core/WipeEffect.h"
#include "render/FillEffect.h"

namespace PicoLED
{

namespace EffectParameters = Render::EffectsHelper;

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

Render::EffectParameterDescriptor makeBackgroundModeParameter()
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::BackgroundModeParameterId);
    descriptor.displayName = "Background Mode";
    descriptor.valueType = Render::EffectParameterValueType::Enum;
    descriptor.controlType = Render::EffectParameterControlType::Radio;
    descriptor.initialValue = std::string(EffectParameters::BackgroundModeFill);
    descriptor.options = {
        Render::EffectParameterOption{std::string(EffectParameters::BackgroundModeBlack), "Black"},
        Render::EffectParameterOption{std::string(EffectParameters::BackgroundModeWhite), "White"},
        Render::EffectParameterOption{std::string(EffectParameters::BackgroundModeFill), "Fill"},
        Render::EffectParameterOption{std::string(EffectParameters::BackgroundModeFillComplimentary),
                                      "Fill Complimentary"},
        Render::EffectParameterOption{std::string(EffectParameters::BackgroundModeBrightest), "Brightest"},
        Render::EffectParameterOption{std::string(EffectParameters::BackgroundModeDarkest), "Darkest"},
        Render::EffectParameterOption{std::string(EffectParameters::BackgroundModeAverage), "Average"},
        Render::EffectParameterOption{std::string(EffectParameters::BackgroundModeBrightestComplimentary),
                                      "Brightest Complimentary"},
        Render::EffectParameterOption{std::string(EffectParameters::BackgroundModeDarkestComplimentary),
                                      "Darkest Complimentary"},
        Render::EffectParameterOption{std::string(EffectParameters::BackgroundModeAverageComplimentary),
                                      "Average Complimentary"},
    };
    return descriptor;
}

Render::EffectParameterDescriptor makeBlinkBackgroundModeParameter()
{
    Render::EffectParameterDescriptor descriptor = makeBackgroundModeParameter();
    descriptor.initialValue = std::string(EffectParameters::BackgroundModeBlack);
    return descriptor;
}

Render::EffectParameterDescriptor makeTransitionBackgroundModeParameter(std::string_view initialValue)
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::BackgroundModeParameterId);
    descriptor.displayName = "Background Mode";
    descriptor.valueType = Render::EffectParameterValueType::Enum;
    descriptor.controlType = Render::EffectParameterControlType::Radio;
    descriptor.initialValue = std::string(initialValue);
    descriptor.options = {
        Render::EffectParameterOption{std::string(EffectParameters::BackgroundModeBlack), "Black"},
        Render::EffectParameterOption{std::string(EffectParameters::BackgroundModeFill), "Fill"},
    };
    return descriptor;
}

Render::EffectParameterDescriptor makeWrapModeParameter()
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::WrapModeParameterId);
    descriptor.displayName = "Wrap Mode";
    descriptor.valueType = Render::EffectParameterValueType::Enum;
    descriptor.controlType = Render::EffectParameterControlType::Select;
    descriptor.initialValue = std::string(EffectParameters::WrapModeCircular);
    descriptor.options = {
        Render::EffectParameterOption{std::string(EffectParameters::WrapModeClamp), "Clamp"},
        Render::EffectParameterOption{std::string(EffectParameters::WrapModeCircular), "Circular"},
        Render::EffectParameterOption{std::string(EffectParameters::WrapModeMirror), "Mirror"},
        Render::EffectParameterOption{std::string(EffectParameters::WrapModeHoldFirst), "Hold First"},
        Render::EffectParameterOption{std::string(EffectParameters::WrapModeHoldLast), "Hold Last"},
        Render::EffectParameterOption{std::string(EffectParameters::WrapModeBlackout), "Blackout"},
    };
    return descriptor;
}

Render::EffectParameterDescriptor makeBlendModeParameter()
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::BlendModeParameterId);
    descriptor.displayName = "Blend Mode";
    descriptor.valueType = Render::EffectParameterValueType::Enum;
    descriptor.controlType = Render::EffectParameterControlType::Select;
    descriptor.initialValue = std::string(EffectParameters::BlendModeLinear);
    descriptor.options = {
        Render::EffectParameterOption{std::string(EffectParameters::BlendModeLinear), "Linear"},
        Render::EffectParameterOption{std::string(EffectParameters::BlendModeNearest), "Nearest"},
        Render::EffectParameterOption{std::string(EffectParameters::BlendModeStep), "Step"},
        Render::EffectParameterOption{std::string(EffectParameters::BlendModeHoldMidpoint), "Hold Midpoint"},
        Render::EffectParameterOption{std::string(EffectParameters::BlendModeSmoothstep), "Smoothstep"},
        Render::EffectParameterOption{std::string(EffectParameters::BlendModeCubic), "Cubic"},
        Render::EffectParameterOption{std::string(EffectParameters::BlendModeCosine), "Cosine"},
        Render::EffectParameterOption{std::string(EffectParameters::BlendModeGammaLinear), "Gamma Linear"},
        Render::EffectParameterOption{std::string(EffectParameters::BlendModeDitheredLinear), "Dithered Linear"},
    };
    return descriptor;
}

Render::EffectParameterDescriptor makeScalePaletteParameter()
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::ScalePaletteParameterId);
    descriptor.displayName = "Scale Palette";
    descriptor.valueType = Render::EffectParameterValueType::Enum;
    descriptor.controlType = Render::EffectParameterControlType::Radio;
    descriptor.initialValue = std::string(EffectParameters::ScalePaletteOff);
    descriptor.options = {
        Render::EffectParameterOption{std::string(EffectParameters::ScalePaletteOff), "Off"},
        Render::EffectParameterOption{std::string(EffectParameters::ScalePaletteOn), "On"},
    };
    return descriptor;
}

Render::EffectParameterDescriptor makeWaveformParameter(std::string_view initialValue)
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::WaveformParameterId);
    descriptor.displayName = "Waveform";
    descriptor.valueType = Render::EffectParameterValueType::Enum;
    descriptor.controlType = Render::EffectParameterControlType::Select;
    descriptor.initialValue = std::string(initialValue);
    descriptor.options = {
        Render::EffectParameterOption{std::string(EffectParameters::WaveformSine), "Sine"},
        Render::EffectParameterOption{std::string(EffectParameters::WaveformTriangle), "Triangle"},
        Render::EffectParameterOption{std::string(EffectParameters::WaveformSaw), "Saw"},
        Render::EffectParameterOption{std::string(EffectParameters::WaveformPulse), "Pulse"},
        Render::EffectParameterOption{std::string(EffectParameters::WaveformEasedBreathe), "Eased Breathe"},
    };
    return descriptor;
}

Render::EffectParameterDescriptor makePulseBackgroundModeParameter()
{
    Render::EffectParameterDescriptor descriptor = makeBackgroundModeParameter();
    return descriptor;
}

Render::EffectParameterDescriptor makeMinimumLevelParameter()
{
    return makeFloatSliderParameter(EffectParameters::MinimumLevelParameterId, "Minimum Level", 0.20f, 0.0f, 1.0f);
}

Render::EffectParameterDescriptor makeMaximumLevelParameter()
{
    return makeFloatSliderParameter(EffectParameters::MaximumLevelParameterId, "Maximum Level", 1.0f, 0.0f, 1.0f);
}

Render::EffectParameterDescriptor makePhaseOffsetFractionParameter()
{
    return makeFloatSliderParameter(EffectParameters::PhaseOffsetFractionParameterId, "Phase Offset", 0.0f, 0.0f, 1.0f);
}

Render::EffectParameterDescriptor makePhaseTimeParameter(int32_t initialValue = 1000)
{
    return makeIntegerNumericParameter(EffectParameters::PhaseTimeMsParameterId, "Phase Time", initialValue, 0, 10000,
                                       "ms");
}

Render::EffectParameterDescriptor makeTravelTimeParameter(int32_t initialValue = 1000)
{
    return makeIntegerNumericParameter(EffectParameters::TravelTimeMsParameterId, "Travel Time", initialValue, 0, 10000,
                                       "ms");
}

Render::EffectParameterDescriptor makeColorRichnessParameter()
{
    return makeFloatSliderParameter(EffectParameters::BlendAmountParameterId, "Color Richness", 1.0f, 0.0f, 1.0f);
}

Render::EffectRegistration makeFillRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::DefaultEffectId);
    registration.displayName = std::string(EffectsCoreModule::DefaultEffectDisplayName);
    registration.description =
        "Parameterized palette-fill fallback/default effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::DefaultEffectTags);
    registration.stageKind = Render::EffectStageKind::Source;
    registration.palette.required = true;
    registration.palette.applicationMode = Render::EffectPaletteApplicationMode::BlendWithParameters;
    registration.palette.allowsPaletteSelection = true;
    registration.parameters = {
        makeIntegerSliderParameter(EffectParameters::PhaseRateParameterId, "Phase Rate", 0, 0, 255),
        makeIntegerSliderParameter(EffectParameters::TravelRateParameterId, "Travel Rate", 0, 0, 255),
        makeFloatSliderParameter(EffectParameters::EdgeSoftnessParameterId, "Edge Softness", 0.15f, 0.0f, 1.0f),
        makeBackgroundModeParameter(),
        makeWrapModeParameter(),
        makeBlendModeParameter(),
        makeScalePaletteParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::FillEffect>(); };
    return registration;
}

Render::EffectRegistration makeBlinkRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::BlinkEffectId);
    registration.displayName = std::string(EffectsCoreModule::BlinkEffectDisplayName);
    registration.description = "Parameterized blink-gate effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::BlinkEffectTags);
    registration.stageKind = Render::EffectStageKind::Source;
    registration.palette.required = true;
    registration.palette.applicationMode = Render::EffectPaletteApplicationMode::BlendWithParameters;
    registration.palette.allowsPaletteSelection = true;
    registration.parameters = {
        makeIntegerNumericParameter(EffectParameters::CycleTimeMsParameterId, "Cycle Time", 1000, 0, 10000, "ms"),
        makeFloatSliderParameter(EffectParameters::LitFractionParameterId, "Lit Fraction", 0.50f, 0.05f, 0.95f),
        makeBlinkBackgroundModeParameter(),
        makeScalePaletteParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::BlinkEffect>(); };
    return registration;
}

Render::EffectRegistration makeFadeRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::FadeEffectId);
    registration.displayName = std::string(EffectsCoreModule::FadeEffectDisplayName);
    registration.description = "Parameterized pulse-mix fade effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::FadeEffectTags);
    registration.stageKind = Render::EffectStageKind::Source;
    registration.palette.required = true;
    registration.palette.applicationMode = Render::EffectPaletteApplicationMode::BlendWithParameters;
    registration.palette.allowsPaletteSelection = true;
    registration.parameters = {
        makeIntegerNumericParameter(EffectParameters::CycleTimeMsParameterId, "Cycle Time", 1000, 0, 10000, "ms"),
        makeFloatSliderParameter(EffectParameters::BlendAmountParameterId, "Blend Amount", 1.0f, 0.0f, 1.0f),
        makePulseBackgroundModeParameter(),
        makeWaveformParameter(EffectParameters::WaveformSine),
        makeScalePaletteParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::FadeEffect>(); };
    return registration;
}

Render::EffectRegistration makeWipeRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::WipeEffectId);
    registration.displayName = std::string(EffectsCoreModule::WipeEffectDisplayName);
    registration.description =
        "Parameterized one-way travelling transition effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::WipeEffectTags);
    registration.stageKind = Render::EffectStageKind::Source;
    registration.palette.required = true;
    registration.palette.applicationMode = Render::EffectPaletteApplicationMode::BlendWithParameters;
    registration.palette.allowsPaletteSelection = true;
    registration.parameters = {
        makeTravelTimeParameter(),
        makeFloatSliderParameter(EffectParameters::EdgeSoftnessParameterId, "Edge Softness", 0.0f, 0.0f, 1.0f),
        makeTransitionBackgroundModeParameter(EffectParameters::BackgroundModeBlack),
        makeScalePaletteParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::WipeEffect>(); };
    return registration;
}

Render::EffectRegistration makeSweepRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::SweepEffectId);
    registration.displayName = std::string(EffectsCoreModule::SweepEffectDisplayName);
    registration.description =
        "Parameterized bounce-refill travelling transition effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::SweepEffectTags);
    registration.stageKind = Render::EffectStageKind::Source;
    registration.palette.required = true;
    registration.palette.applicationMode = Render::EffectPaletteApplicationMode::BlendWithParameters;
    registration.palette.allowsPaletteSelection = true;
    registration.parameters = {
        makeTravelTimeParameter(),
        makeFloatSliderParameter(EffectParameters::EdgeSoftnessParameterId, "Edge Softness", 0.10f, 0.0f, 1.0f),
        makeTransitionBackgroundModeParameter(EffectParameters::BackgroundModeFill),
        makeScalePaletteParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::SweepEffect>(); };
    return registration;
}

Render::EffectRegistration makeColorloopRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::ColorloopEffectId);
    registration.displayName = std::string(EffectsCoreModule::ColorloopEffectDisplayName);
    registration.description =
        "Parameterized palette-space color cycling effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::ColorloopEffectTags);
    registration.stageKind = Render::EffectStageKind::Source;
    registration.palette.required = true;
    registration.palette.applicationMode = Render::EffectPaletteApplicationMode::BlendWithParameters;
    registration.palette.allowsPaletteSelection = true;
    registration.parameters = {
        makePhaseTimeParameter(),
        makePhaseOffsetFractionParameter(),
        makeColorRichnessParameter(),
        makeScalePaletteParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::ColorloopEffect>(); };
    return registration;
}

Render::EffectRegistration makeIntensityOverlayRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::IntensityOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::IntensityOverlayEffectDisplayName);
    registration.description =
        "Waveform-driven intensity filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::IntensityOverlayEffectTags);
    registration.stageKind = Render::EffectStageKind::Filter;
    registration.palette.required = true;
    registration.palette.applicationMode = Render::EffectPaletteApplicationMode::BlendWithParameters;
    registration.palette.allowsPaletteSelection = true;
    registration.parameters = {
        makeIntegerNumericParameter(EffectParameters::CycleTimeMsParameterId, "Cycle Time", 1000, 0, 10000, "ms"),
        makePhaseOffsetFractionParameter(),
        makeMinimumLevelParameter(),
        makeMaximumLevelParameter(),
        makeWaveformParameter(EffectParameters::WaveformSine),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::IntensityOverlayEffect>(); };
    return registration;
}

} // namespace

EffectsCoreModule::EffectsCoreModule()
    : EffectModule(ModuleName, EffectModuleRegistrationPhase::Configure, 20, false, true)
{
}

bool EffectsCoreModule::registerEffects(EffectRegistrar& registrar)
{
    if (!registrar.registerEffect(makeFillRegistration()))
    {
        return false;
    }

    if (!registrar.registerEffect(makeBlinkRegistration()))
    {
        return false;
    }

    if (!registrar.registerEffect(makeFadeRegistration()))
    {
        return false;
    }

    if (!registrar.registerEffect(makeWipeRegistration()))
    {
        return false;
    }

    if (!registrar.registerEffect(makeSweepRegistration()))
    {
        return false;
    }

    if (!registrar.registerEffect(makeColorloopRegistration()))
    {
        return false;
    }

    return registrar.registerEffect(makeIntensityOverlayRegistration());
}

} // namespace PicoLED