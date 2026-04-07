#include "modules/effects_core/firmware/EffectsCoreModule.h"

#include <utility>

#include "kernel/EffectManager.h"
#include "modules/effects_core/firmware/ColorLoopEffect.h"
#include "modules/effects_core/firmware/ComplementOverlay.h"
#include "modules/effects_core/firmware/FlickerOverlay.h"
#include "modules/effects_core/firmware/IntensityInSpaceOverlay.h"
#include "modules/effects_core/firmware/IntensityInTimeOverlay.h"
#include "modules/effects_core/firmware/SparkleOverlay.h"
#include "modules/effects_core/firmware/WipeTravelEffect.h"
#include "render/FillEffect.h"
#include "render/RuntimePaletteTypes.h"
#include "render/WaveformEngine.h"

namespace LumaLink
{

namespace EffectParameters = Render::EffectsHelper;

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

Render::EffectParameterDescriptor makeFloatNumericParameter(std::string_view id, std::string_view displayName,
                                                            float initialValue, float minValue, float maxValue,
                                                            std::string_view unit = {})
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(id);
    descriptor.displayName = std::string(displayName);
    descriptor.valueType = Render::EffectParameterValueType::Float;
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

Render::EffectParameterDescriptor
makeBackgroundModeParameter(std::string_view initialValue = EffectParameters::BackgroundModeFill)
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::BackgroundModeParameterId);
    descriptor.displayName = "Background Mode";
    descriptor.valueType = Render::EffectParameterValueType::Enum;
    descriptor.controlType = Render::EffectParameterControlType::Radio;
    descriptor.initialValue = std::string(initialValue);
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

Render::EffectParameterDescriptor makeTravelModeParameter(std::string_view initialValue)
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::TravelModeParameterId);
    descriptor.displayName = "Travel Mode";
    descriptor.valueType = Render::EffectParameterValueType::Enum;
    descriptor.controlType = Render::EffectParameterControlType::Radio;
    descriptor.initialValue = std::string(initialValue);
    descriptor.options = {
        Render::EffectParameterOption{std::string(EffectParameters::TravelModeOneWayReset), "One-Way Reset"},
        Render::EffectParameterOption{std::string(EffectParameters::TravelModeBounceRefill), "Bounce Refill"},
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
    descriptor.valueType = Render::EffectParameterValueType::Boolean;
    descriptor.controlType = Render::EffectParameterControlType::Auto;
    descriptor.initialValue = false;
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

Render::EffectParameterDescriptor
makePhaseSkewParameter(float initialValue = Render::WaveformEngine::SymmetricPhaseSkew)
{
    return makeFloatSliderParameter(Render::WaveformEngine::PhaseSkewParameterId, "Phase Skew", initialValue, 0.0f,
                                    1.0f);
}

Render::EffectParameterDescriptor makeMinimumLevelParameter()
{
    return makeFloatSliderParameter(EffectParameters::MinimumLevelParameterId, "Minimum Level", 0.20f, 0.0f, 1.0f);
}

Render::EffectParameterDescriptor makeDensityParameter(float initialValue)
{
    return makeFloatSliderParameter(EffectParameters::DensityParameterId, "Density", initialValue, 0.0f, 1.0f);
}

Render::EffectParameterDescriptor makeFlickerDepthParameter(float initialValue)
{
    return makeFloatSliderParameter(EffectParameters::FlickerDepthParameterId, "Flicker Depth", initialValue, 0.0f,
                                    1.0f);
}

Render::EffectParameterDescriptor makeBackgroundLevelParameter(float initialValue)
{
    return makeFloatSliderParameter(EffectParameters::BackgroundLevelParameterId, "Background Level", initialValue,
                                    0.0f, 1.0f);
}

Render::EffectParameterDescriptor makeBlendAmountParameter(float initialValue)
{
    return makeFloatSliderParameter(EffectParameters::BlendAmountParameterId, "Blend Amount", initialValue, 0.0f, 1.0f);
}

Render::EffectParameterDescriptor makeRgbOnlyParameter(bool initialValue)
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::RgbOnlyParameterId);
    descriptor.displayName = "RGB Only";
    descriptor.valueType = Render::EffectParameterValueType::Boolean;
    descriptor.controlType = Render::EffectParameterControlType::Auto;
    descriptor.initialValue = initialValue;
    return descriptor;
}

Render::EffectParameterDescriptor makeMaximumLevelParameter()
{
    return makeFloatSliderParameter(EffectParameters::MaximumLevelParameterId, "Maximum Level", 1.0f, 0.0f, 1.0f);
}

Render::EffectParameterDescriptor makePhaseOffsetFractionParameter()
{
    return makeFloatSliderParameter(EffectParameters::PhaseOffsetFractionParameterId, "Phase Offset", 0.0f, 0.0f, 1.0f);
}

[[nodiscard]] float unitIntervalDefault(const Render::WaveformEngine::waveform_value_t value)
{
    return Render::WaveformEngine::unitIntervalToFloat(value);
}

Render::EffectParameterDescriptor makeScrollRateParameter(float initialValue, float minValue, float maxValue)
{
    return makeFloatNumericParameter(EffectParameters::ScrollRateParameterId, "Scroll Duration (sec)", initialValue,
                                     minValue, maxValue, "sec");
}

Render::EffectParameterDescriptor
makeDriftRateParameter(float initialValue = Render::IntensityInSpaceOverlay::DefaultDriftDurationSeconds)
{
    return makeFloatNumericParameter(EffectParameters::DriftRateParameterId, "Drift Duration (sec)", initialValue, 0.5f,
                                     120.0f, "sec");
}

Render::EffectParameterDescriptor
makeTravelRateParameter(float initialValue = Render::WipeTravelEffect::DefaultTravelDurationSeconds)
{
    return makeFloatNumericParameter(EffectParameters::TravelRateParameterId, "Travel Duration (sec)", initialValue,
                                     0.25f, 30.0f, "sec");
}

Render::EffectParameterDescriptor
makeChurnRateParameter(float initialValue = Render::SparkleOverlay::DefaultChurnDurationSeconds)
{
    return makeFloatNumericParameter(EffectParameters::ChurnRateParameterId, "Churn Duration (sec)", initialValue,
                                     0.02f, 5.0f, "sec");
}

Render::EffectParameterDescriptor makePaletteStepParameter(int32_t initialValue = 1)
{
    return makeIntegerNumericParameter(EffectParameters::PaletteStepParameterId, "Palette Step", initialValue, 0,
                                       static_cast<int32_t>(LumaLink::PaletteDomainMaxIndex));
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
    registration.parameters = {
        makeScrollRateParameter(Render::FillEffect::DefaultScrollDurationSeconds, 0.5f, 120.0f),
        makeWrapModeParameter(),
        makeBlendModeParameter(),
        makeScalePaletteParameter(),
        makePaletteStepParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::FillEffect>(); };
    return registration;
}

Render::EffectRegistration makeIntensityInTimeOverlayRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::IntensityInTimeOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::IntensityInTimeOverlayEffectDisplayName);
    registration.description =
        "Waveform-driven time-domain intensity filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::IntensityInTimeOverlayEffectTags);
    registration.stageKind = Render::EffectStageKind::Filter;
    registration.parameters = {
        makeFloatNumericParameter(EffectParameters::CycleRateParameterId, "Cycle Duration (sec)",
                                  Render::IntensityInTimeOverlay::DefaultCycleDurationSeconds, 0.25f, 60.0f, "sec"),
        makePhaseOffsetFractionParameter(),
        makePhaseSkewParameter(),
        makeFloatSliderParameter(EffectParameters::MinimumLevelParameterId, "Minimum Level", 0.0f, 0.0f, 1.0f),
        makeMaximumLevelParameter(),
        makeWaveformParameter(EffectParameters::WaveformSine),
        makeBackgroundModeParameter(EffectParameters::BackgroundModeBlack),
        makePaletteStepParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::IntensityInTimeOverlay>(); };
    return registration;
}

Render::EffectRegistration makeWipeTravelRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::WipeTravelEffectId);
    registration.displayName = std::string(EffectsCoreModule::WipeTravelEffectDisplayName);
    registration.description =
        "Parameterized travelling transition effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::WipeTravelEffectTags);
    registration.stageKind = Render::EffectStageKind::Source;
    registration.parameters = {
        makeTravelRateParameter(),
        makeFloatSliderParameter(EffectParameters::EdgeSoftnessParameterId, "Edge Softness", 0.0f, 0.0f, 1.0f),
        makeBackgroundModeParameter(EffectParameters::BackgroundModeBlack),
        makeTravelModeParameter(EffectParameters::TravelModeOneWayReset),
        makeScalePaletteParameter(),
        makePaletteStepParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::WipeTravelEffect>(); };
    return registration;
}

Render::EffectRegistration makeColorLoopRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::ColorLoopEffectId);
    registration.displayName = std::string(EffectsCoreModule::ColorLoopEffectDisplayName);
    registration.description =
        "Parameterized palette-space color cycling effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::ColorLoopEffectTags);
    registration.stageKind = Render::EffectStageKind::Source;
    registration.parameters = {
        makeScrollRateParameter(Render::ColorLoopEffect::DefaultScrollDurationSeconds, 0.5f, 60.0f),
        makePhaseOffsetFractionParameter(),
        makeScalePaletteParameter(),
        makePaletteStepParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::ColorLoopEffect>(); };
    return registration;
}

Render::EffectRegistration makeIntensityInSpaceOverlayRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::IntensityInSpaceOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::IntensityInSpaceOverlayEffectDisplayName);
    registration.description =
        "Waveform-driven space-domain intensity filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::IntensityInSpaceOverlayEffectTags);
    registration.stageKind = Render::EffectStageKind::Filter;
    registration.parameters = {
        makeDriftRateParameter(Render::IntensityInSpaceOverlay::DefaultDriftDurationSeconds),
        makePhaseOffsetFractionParameter(),
        makePhaseSkewParameter(),
        makeMinimumLevelParameter(),
        makeMaximumLevelParameter(),
        makeWaveformParameter(EffectParameters::WaveformSine),
        makeBackgroundModeParameter(EffectParameters::BackgroundModeBlack),
        makePaletteStepParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr
    { return std::make_unique<Render::IntensityInSpaceOverlay>(); };
    return registration;
}

Render::EffectRegistration makeSparkleOverlayRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::SparkleOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::SparkleOverlayEffectDisplayName);
    registration.description =
        "Deterministic sparkle/glitter filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::SparkleOverlayEffectTags);
    registration.stageKind = Render::EffectStageKind::Filter;
    registration.parameters = {
        makeChurnRateParameter(Render::SparkleOverlay::DefaultChurnDurationSeconds),
        makeDensityParameter(unitIntervalDefault(Render::SparkleOverlay::DefaultDensity)),
        makeBackgroundModeParameter(EffectParameters::BackgroundModeBlack),
        makeBackgroundLevelParameter(unitIntervalDefault(Render::SparkleOverlay::DefaultBackgroundLevel)),
        makePaletteStepParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::SparkleOverlay>(); };
    return registration;
}

Render::EffectRegistration makeFlickerOverlayRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::FlickerOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::FlickerOverlayEffectDisplayName);
    registration.description =
        "Deterministic multi-envelope intensity flicker filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::FlickerOverlayEffectTags);
    registration.stageKind = Render::EffectStageKind::Filter;
    registration.parameters = {
        makeFloatNumericParameter(EffectParameters::CycleRateParameterId, "Cycle Duration (sec)",
                                  Render::FlickerOverlay::DefaultCycleDurationSeconds, 0.1f, 10.0f, "sec"),
        makeFlickerDepthParameter(unitIntervalDefault(Render::FlickerOverlay::DefaultFlickerDepth)),
        makeDensityParameter(unitIntervalDefault(Render::FlickerOverlay::DefaultDensity)),
        makeBackgroundModeParameter(EffectParameters::BackgroundModeBlack),
        makePaletteStepParameter(),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::FlickerOverlay>(); };
    return registration;
}

Render::EffectRegistration makeComplementOverlayRegistration()
{
    Render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::ComplementOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::ComplementOverlayEffectDisplayName);
    registration.description = "Foreground complement remap overlay with controllable blend strength contributed by "
                               "the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::ComplementOverlayEffectTags);
    registration.stageKind = Render::EffectStageKind::Filter;
    registration.parameters = {
        makeBlendAmountParameter(Render::ComplementOverlay::DefaultBlendAmount),
        makeRgbOnlyParameter(Render::ComplementOverlay::DefaultRgbOnly),
    };
    registration.factory = []() -> Render::BaseEffectPtr { return std::make_unique<Render::ComplementOverlay>(); };
    return registration;
}

[[nodiscard]] bool registerModuleEffect(EffectManager& effectManager, const std::string_view sourceModule,
                                        Render::EffectRegistration registration)
{
    registration.sourceModule = std::string(sourceModule);
    return effectManager.registerEffect(std::move(registration));
}

} // namespace

EffectsCoreModule::EffectsCoreModule() : Module(ModuleName, 20, false)
{
}

bool EffectsCoreModule::configure(ServiceRegistry& services)
{
    EffectManager* effectManager = services.find<EffectManager>(ServiceRegistry::EffectManagerServiceTag);
    if (effectManager == nullptr)
    {
        return true;
    }

    if (!registerModuleEffect(*effectManager, name(), makeFillRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager, name(), makeIntensityInTimeOverlayRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager, name(), makeWipeTravelRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager, name(), makeColorLoopRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager, name(), makeIntensityInSpaceOverlayRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager, name(), makeFlickerOverlayRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager, name(), makeComplementOverlayRegistration()))
    {
        return false;
    }

    return registerModuleEffect(*effectManager, name(), makeSparkleOverlayRegistration());
}

} // namespace LumaLink