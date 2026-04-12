#include "modules/effects_core/firmware/EffectsCoreModule.h"

#include <limits>
#include <utility>

#include "colors/palette/Generators.h"
#include "colors/palette/Sampling.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/RenderingManager.h"
#include "module/ServiceRegistry.h"
#include "modules/effects_core/firmware/EffectManager.h"
#include "modules/effects_core/firmware/PaletteCatalogStore.h"
#include "modules/effects_core/firmware/api/CatalogController.h"
#include "modules/effects_core/firmware/api/RenderingController.h"
#include "modules/effects_core/firmware/api/RenderingService.h"
#include "modules/effects_core/firmware/api/SceneController.h"
#include "modules/effects_core/firmware/effects/ColorLoopEffect.h"
#include "modules/effects_core/firmware/effects/ComplementOverlay.h"
#include "modules/effects_core/firmware/effects/FlickerOverlay.h"
#include "modules/effects_core/firmware/effects/IntensityInSpaceOverlay.h"
#include "modules/effects_core/firmware/effects/IntensityInTimeOverlay.h"
#include "modules/effects_core/firmware/effects/SparkleOverlay.h"
#include "modules/effects_core/firmware/effects/FillEffect.h"
#include "modules/effects_core/firmware/scenes/SceneApplicationService.h"
#include "modules/effects_core/firmware/scenes/SceneManager.h"
#include "modules/effects_core/firmware/effects/WaveformEngine.h"
#include "modules/effects_core/firmware/effects/WipeTravelEffect.h"
#include "render/OutputFactory.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink
{

namespace EffectParameters = render::effects_helper;

namespace
{

 RuntimePaletteFactory makeRainbowPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RainbowPaletteGenerator<lw::Color>>();
        return palette;
    };
}

 RuntimePaletteFactory makeTemporalRainbowPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::TemporalRainbowPaletteGenerator<lw::Color>>();
        return palette;
    };
}

 RuntimePaletteFactory makeRandomSmoothPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RandomSmoothPaletteGenerator<lw::Color>>();
        return palette;
    };
}

 RuntimePaletteFactory makeRandomCyclePaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RandomCyclePaletteGenerator<lw::Color>>();
        return palette;
    };
}

 render::EffectParameterDescriptor
makeIntegerPaletteParameter(const std::string_view id, const std::string_view displayName,
                            const render::EffectParameterControlType controlType, const int32_t initialValue,
                            const int32_t minValue, const int32_t maxValue)
{
    render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(id);
    descriptor.displayName = std::string(displayName);
    descriptor.valueType = render::EffectParameterValueType::Integer;
    descriptor.controlType = controlType;
    descriptor.initialValue = initialValue;
    descriptor.minValue = minValue;
    descriptor.maxValue = maxValue;
    return descriptor;
}

 std::vector<render::EffectParameterDescriptor> makeRainbowPaletteParameters()
{
    return {
        makeIntegerPaletteParameter("stop_count", "Stop Count", render::EffectParameterControlType::Numeric, 16, 0,
                                    255),
        makeIntegerPaletteParameter("saturation", "Saturation", render::EffectParameterControlType::Slider, 255, 0,
                                    255),
        makeIntegerPaletteParameter("brightness", "Brightness", render::EffectParameterControlType::Slider, 255, 0,
                                    255),
        makeIntegerPaletteParameter("hue_offset", "Hue Offset", render::EffectParameterControlType::Slider, 0, 0,
                                    255),
    };
}

 std::vector<render::EffectParameterDescriptor> makeTemporalRainbowPaletteParameters()
{
    return {
        makeIntegerPaletteParameter("stop_count", "Stop Count", render::EffectParameterControlType::Numeric, 16, 0,
                                    255),
        makeIntegerPaletteParameter("saturation", "Saturation", render::EffectParameterControlType::Slider, 255, 0,
                                    255),
        makeIntegerPaletteParameter("brightness", "Brightness", render::EffectParameterControlType::Slider, 255, 0,
                                    255),
        makeIntegerPaletteParameter("hue_offset", "Hue Offset", render::EffectParameterControlType::Slider, 0, 0,
                                    255),
        makeIntegerPaletteParameter("step_index", "Step Index", render::EffectParameterControlType::Numeric, 0, 0,
                                    std::numeric_limits<int32_t>::max()),
    };
}

 std::vector<render::EffectParameterDescriptor> makeRandomSmoothPaletteParameters()
{
    return {
        makeIntegerPaletteParameter("stop_count", "Stop Count", render::EffectParameterControlType::Numeric, 8, 0,
                                    255),
        makeIntegerPaletteParameter("seed", "Seed", render::EffectParameterControlType::Numeric, 0, 0,
                                    std::numeric_limits<int32_t>::max()),
        makeIntegerPaletteParameter("progress_step", "Progress Step", render::EffectParameterControlType::Slider, 12,
                                    0, 255),
    };
}

 std::vector<render::EffectParameterDescriptor> makeRandomCyclePaletteParameters()
{
    return {
        makeIntegerPaletteParameter("stop_count", "Stop Count", render::EffectParameterControlType::Numeric, 8, 0,
                                    255),
        makeIntegerPaletteParameter("seed", "Seed", render::EffectParameterControlType::Numeric, 0, 0,
                                    std::numeric_limits<int32_t>::max()),
        makeIntegerPaletteParameter("cycle_step", "Cycle Step", render::EffectParameterControlType::Slider, 8, 0,
                                    255),
    };
}

 bool registerBuiltInPalettes(PaletteCatalogStore& paletteCatalogStore)
{
    return paletteCatalogStore.registerPalette("lw.random-cycle", "Random Cycle", makeRandomCyclePaletteParameters(),
                                               makeRandomCyclePaletteFactory()) &&
           paletteCatalogStore.registerPalette("lw.random-smooth", "Random Smooth", makeRandomSmoothPaletteParameters(),
                                               makeRandomSmoothPaletteFactory()) &&
           paletteCatalogStore.registerPalette("lw.rainbow", "Rainbow", makeRainbowPaletteParameters(),
                                               makeRainbowPaletteFactory()) &&
           paletteCatalogStore.registerPalette("lw.temporal-rainbow", "Temporal Rainbow",
                                               makeTemporalRainbowPaletteParameters(),
                                               makeTemporalRainbowPaletteFactory());
}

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

render::EffectParameterDescriptor makeFloatNumericParameter(std::string_view id, std::string_view displayName,
                                                            float initialValue, float minValue, float maxValue,
                                                            std::string_view unit = {})
{
    render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(id);
    descriptor.displayName = std::string(displayName);
    descriptor.valueType = render::EffectParameterValueType::Float;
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

render::EffectParameterDescriptor
makeBackgroundModeParameter(std::string_view initialValue = EffectParameters::BackgroundModeFill)
{
    render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::BackgroundModeParameterId);
    descriptor.displayName = "Background Mode";
    descriptor.valueType = render::EffectParameterValueType::Enum;
    descriptor.controlType = render::EffectParameterControlType::Radio;
    descriptor.initialValue = std::string(initialValue);
    descriptor.options = {
        render::EffectParameterOption{std::string(EffectParameters::BackgroundModeBlack), "Black"},
        render::EffectParameterOption{std::string(EffectParameters::BackgroundModeWhite), "White"},
        render::EffectParameterOption{std::string(EffectParameters::BackgroundModeFill), "Fill"},
        render::EffectParameterOption{std::string(EffectParameters::BackgroundModeFillComplimentary),
                                      "Fill Complimentary"},
        render::EffectParameterOption{std::string(EffectParameters::BackgroundModeBrightest), "Brightest"},
        render::EffectParameterOption{std::string(EffectParameters::BackgroundModeDarkest), "Darkest"},
        render::EffectParameterOption{std::string(EffectParameters::BackgroundModeAverage), "Average"},
        render::EffectParameterOption{std::string(EffectParameters::BackgroundModeBrightestComplimentary),
                                      "Brightest Complimentary"},
        render::EffectParameterOption{std::string(EffectParameters::BackgroundModeDarkestComplimentary),
                                      "Darkest Complimentary"},
        render::EffectParameterOption{std::string(EffectParameters::BackgroundModeAverageComplimentary),
                                      "Average Complimentary"},
    };
    return descriptor;
}

render::EffectParameterDescriptor makeTravelModeParameter(std::string_view initialValue)
{
    render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::TravelModeParameterId);
    descriptor.displayName = "Travel Mode";
    descriptor.valueType = render::EffectParameterValueType::Enum;
    descriptor.controlType = render::EffectParameterControlType::Radio;
    descriptor.initialValue = std::string(initialValue);
    descriptor.options = {
        render::EffectParameterOption{std::string(EffectParameters::TravelModeOneWayReset), "One-Way Reset"},
        render::EffectParameterOption{std::string(EffectParameters::TravelModeBounceRefill), "Bounce Refill"},
    };
    return descriptor;
}

render::EffectParameterDescriptor makeWrapModeParameter()
{
    render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::WrapModeParameterId);
    descriptor.displayName = "Wrap Mode";
    descriptor.valueType = render::EffectParameterValueType::Enum;
    descriptor.controlType = render::EffectParameterControlType::Select;
    descriptor.initialValue = std::string(EffectParameters::WrapModeCircular);
    descriptor.options = {
        render::EffectParameterOption{std::string(EffectParameters::WrapModeClamp), "Clamp"},
        render::EffectParameterOption{std::string(EffectParameters::WrapModeCircular), "Circular"},
        render::EffectParameterOption{std::string(EffectParameters::WrapModeMirror), "Mirror"},
        render::EffectParameterOption{std::string(EffectParameters::WrapModeHoldFirst), "Hold First"},
        render::EffectParameterOption{std::string(EffectParameters::WrapModeHoldLast), "Hold Last"},
        render::EffectParameterOption{std::string(EffectParameters::WrapModeBlackout), "Blackout"},
    };
    return descriptor;
}

render::EffectParameterDescriptor makeBlendModeParameter()
{
    render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::BlendModeParameterId);
    descriptor.displayName = "Blend Mode";
    descriptor.valueType = render::EffectParameterValueType::Enum;
    descriptor.controlType = render::EffectParameterControlType::Select;
    descriptor.initialValue = std::string(EffectParameters::BlendModeLinear);
    descriptor.options = {
        render::EffectParameterOption{std::string(EffectParameters::BlendModeLinear), "Linear"},
        render::EffectParameterOption{std::string(EffectParameters::BlendModeNearest), "Nearest"},
        render::EffectParameterOption{std::string(EffectParameters::BlendModeStep), "Step"},
        render::EffectParameterOption{std::string(EffectParameters::BlendModeHoldMidpoint), "Hold Midpoint"},
        render::EffectParameterOption{std::string(EffectParameters::BlendModeSmoothstep), "Smoothstep"},
        render::EffectParameterOption{std::string(EffectParameters::BlendModeCubic), "Cubic"},
        render::EffectParameterOption{std::string(EffectParameters::BlendModeCosine), "Cosine"},
        render::EffectParameterOption{std::string(EffectParameters::BlendModeGammaLinear), "Gamma Linear"},
        render::EffectParameterOption{std::string(EffectParameters::BlendModeDitheredLinear), "Dithered Linear"},
    };
    return descriptor;
}

render::EffectParameterDescriptor makeScalePaletteParameter()
{
    render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::ScalePaletteParameterId);
    descriptor.displayName = "Scale Palette";
    descriptor.valueType = render::EffectParameterValueType::Boolean;
    descriptor.controlType = render::EffectParameterControlType::Auto;
    descriptor.initialValue = false;
    return descriptor;
}

render::EffectParameterDescriptor makeWaveformParameter(std::string_view initialValue)
{
    render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::WaveformParameterId);
    descriptor.displayName = "Waveform";
    descriptor.valueType = render::EffectParameterValueType::Enum;
    descriptor.controlType = render::EffectParameterControlType::Select;
    descriptor.initialValue = std::string(initialValue);
    descriptor.options = {
        render::EffectParameterOption{std::string(EffectParameters::WaveformSine), "Sine"},
        render::EffectParameterOption{std::string(EffectParameters::WaveformTriangle), "Triangle"},
        render::EffectParameterOption{std::string(EffectParameters::WaveformSaw), "Saw"},
        render::EffectParameterOption{std::string(EffectParameters::WaveformPulse), "Pulse"},
        render::EffectParameterOption{std::string(EffectParameters::WaveformEasedBreathe), "Eased Breathe"},
    };
    return descriptor;
}

render::EffectParameterDescriptor
makePhaseSkewParameter(float initialValue = render::waveform_engine::SymmetricPhaseSkew)
{
    return makeFloatSliderParameter(render::effects_helper::PhaseSkewParameterId, "Phase Skew", initialValue, 0.0f,
                                    1.0f);
}

render::EffectParameterDescriptor makeMinimumLevelParameter()
{
    return makeFloatSliderParameter(EffectParameters::MinimumLevelParameterId, "Minimum Level", 0.20f, 0.0f, 1.0f);
}

render::EffectParameterDescriptor makeDensityParameter(float initialValue)
{
    return makeFloatSliderParameter(EffectParameters::DensityParameterId, "Density", initialValue, 0.0f, 1.0f);
}

render::EffectParameterDescriptor makeFlickerDepthParameter(float initialValue)
{
    return makeFloatSliderParameter(EffectParameters::FlickerDepthParameterId, "Flicker Depth", initialValue, 0.0f,
                                    1.0f);
}

render::EffectParameterDescriptor makeBackgroundLevelParameter(float initialValue)
{
    return makeFloatSliderParameter(EffectParameters::BackgroundLevelParameterId, "Background Level", initialValue,
                                    0.0f, 1.0f);
}

render::EffectParameterDescriptor makeBlendAmountParameter(float initialValue)
{
    return makeFloatSliderParameter(EffectParameters::BlendAmountParameterId, "Blend Amount", initialValue, 0.0f, 1.0f);
}

render::EffectParameterDescriptor makeRgbOnlyParameter(bool initialValue)
{
    render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(EffectParameters::RgbOnlyParameterId);
    descriptor.displayName = "RGB Only";
    descriptor.valueType = render::EffectParameterValueType::Boolean;
    descriptor.controlType = render::EffectParameterControlType::Auto;
    descriptor.initialValue = initialValue;
    return descriptor;
}

render::EffectParameterDescriptor makeMaximumLevelParameter()
{
    return makeFloatSliderParameter(EffectParameters::MaximumLevelParameterId, "Maximum Level", 1.0f, 0.0f, 1.0f);
}

render::EffectParameterDescriptor makePhaseOffsetFractionParameter()
{
    return makeFloatSliderParameter(EffectParameters::PhaseOffsetFractionParameterId, "Phase Offset", 0.0f, 0.0f, 1.0f);
}

 float unitIntervalDefault(const render::waveform_engine::waveform_value_t value)
{
    return render::waveform_engine::unitIntervalToFloat(value);
}

render::EffectParameterDescriptor makeScrollRateParameter(float initialValue, float minValue, float maxValue)
{
    return makeFloatNumericParameter(EffectParameters::ScrollRateParameterId, "Scroll Duration (sec)", initialValue,
                                     minValue, maxValue, "sec");
}

render::EffectParameterDescriptor
makeDriftRateParameter(float initialValue = render::IntensityInSpaceOverlay::DefaultDriftDurationSeconds)
{
    return makeFloatNumericParameter(EffectParameters::DriftRateParameterId, "Drift Duration (sec)", initialValue, 0.5f,
                                     120.0f, "sec");
}

render::EffectParameterDescriptor
makeTravelRateParameter(float initialValue = render::WipeTravelEffect::DefaultTravelDurationSeconds)
{
    return makeFloatNumericParameter(EffectParameters::TravelRateParameterId, "Travel Duration (sec)", initialValue,
                                     0.25f, 30.0f, "sec");
}

render::EffectParameterDescriptor
makeChurnRateParameter(float initialValue = render::SparkleOverlay::DefaultChurnDurationSeconds)
{
    return makeFloatNumericParameter(EffectParameters::ChurnRateParameterId, "Churn Duration (sec)", initialValue,
                                     0.02f, 5.0f, "sec");
}

render::EffectParameterDescriptor makePaletteStepParameter(int32_t initialValue = 1)
{
    return makeIntegerNumericParameter(EffectParameters::PaletteStepParameterId, "Palette Step", initialValue, 0,
                                       static_cast<int32_t>(lumalink::PaletteDomainMaxIndex));
}

render::EffectRegistration makeFillRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::DefaultEffectId);
    registration.displayName = std::string(EffectsCoreModule::DefaultEffectDisplayName);
    registration.description =
        "Parameterized palette-fill fallback/default effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::DefaultEffectTags);
    registration.stageKind = render::EffectStageKind::Source;
    registration.parameters = {
        makeScrollRateParameter(render::FillEffect::DefaultScrollDurationSeconds, 0.5f, 120.0f),
        makeWrapModeParameter(),
        makeBlendModeParameter(),
        makeScalePaletteParameter(),
        makePaletteStepParameter(),
    };
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<render::FillEffect>(); };
    return registration;
}

render::EffectRegistration makeIntensityInTimeOverlayRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::IntensityInTimeOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::IntensityInTimeOverlayEffectDisplayName);
    registration.description =
        "Waveform-driven time-domain intensity filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::IntensityInTimeOverlayEffectTags);
    registration.stageKind = render::EffectStageKind::Filter;
    registration.parameters = {
        makeFloatNumericParameter(EffectParameters::CycleRateParameterId, "Cycle Duration (sec)",
                                  render::IntensityInTimeOverlay::DefaultCycleDurationSeconds, 0.25f, 60.0f, "sec"),
        makePhaseOffsetFractionParameter(),
        makePhaseSkewParameter(),
        makeFloatSliderParameter(EffectParameters::MinimumLevelParameterId, "Minimum Level", 0.0f, 0.0f, 1.0f),
        makeMaximumLevelParameter(),
        makeWaveformParameter(EffectParameters::WaveformSine),
        makeBackgroundModeParameter(EffectParameters::BackgroundModeBlack),
        makePaletteStepParameter(),
    };
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<render::IntensityInTimeOverlay>(); };
    return registration;
}

render::EffectRegistration makeWipeTravelRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::WipeTravelEffectId);
    registration.displayName = std::string(EffectsCoreModule::WipeTravelEffectDisplayName);
    registration.description =
        "Parameterized travelling transition effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::WipeTravelEffectTags);
    registration.stageKind = render::EffectStageKind::Source;
    registration.parameters = {
        makeTravelRateParameter(),
        makeFloatSliderParameter(EffectParameters::EdgeSoftnessParameterId, "Edge Softness", 0.0f, 0.0f, 1.0f),
        makeBackgroundModeParameter(EffectParameters::BackgroundModeBlack),
        makeTravelModeParameter(EffectParameters::TravelModeOneWayReset),
        makeScalePaletteParameter(),
        makePaletteStepParameter(),
    };
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<render::WipeTravelEffect>(); };
    return registration;
}

render::EffectRegistration makeColorLoopRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::ColorLoopEffectId);
    registration.displayName = std::string(EffectsCoreModule::ColorLoopEffectDisplayName);
    registration.description =
        "Parameterized palette-space color cycling effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::ColorLoopEffectTags);
    registration.stageKind = render::EffectStageKind::Source;
    registration.parameters = {
        makeScrollRateParameter(render::ColorLoopEffect::DefaultScrollDurationSeconds, 0.5f, 60.0f),
        makePhaseOffsetFractionParameter(),
        makeScalePaletteParameter(),
        makePaletteStepParameter(),
    };
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<render::ColorLoopEffect>(); };
    return registration;
}

render::EffectRegistration makeIntensityInSpaceOverlayRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::IntensityInSpaceOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::IntensityInSpaceOverlayEffectDisplayName);
    registration.description =
        "Waveform-driven space-domain intensity filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::IntensityInSpaceOverlayEffectTags);
    registration.stageKind = render::EffectStageKind::Filter;
    registration.parameters = {
        makeDriftRateParameter(render::IntensityInSpaceOverlay::DefaultDriftDurationSeconds),
        makePhaseOffsetFractionParameter(),
        makePhaseSkewParameter(),
        makeMinimumLevelParameter(),
        makeMaximumLevelParameter(),
        makeWaveformParameter(EffectParameters::WaveformSine),
        makeBackgroundModeParameter(EffectParameters::BackgroundModeBlack),
        makePaletteStepParameter(),
    };
    registration.factory = []() -> render::BaseEffectPtr
    { return std::make_unique<render::IntensityInSpaceOverlay>(); };
    return registration;
}

render::EffectRegistration makeSparkleOverlayRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::SparkleOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::SparkleOverlayEffectDisplayName);
    registration.description =
        "Deterministic sparkle/glitter filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::SparkleOverlayEffectTags);
    registration.stageKind = render::EffectStageKind::Filter;
    registration.parameters = {
        makeChurnRateParameter(render::SparkleOverlay::DefaultChurnDurationSeconds),
        makeDensityParameter(unitIntervalDefault(render::SparkleOverlay::DefaultDensity)),
        makeBackgroundModeParameter(EffectParameters::BackgroundModeBlack),
        makeBackgroundLevelParameter(unitIntervalDefault(render::SparkleOverlay::DefaultBackgroundLevel)),
        makePaletteStepParameter(),
    };
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<render::SparkleOverlay>(); };
    return registration;
}

render::EffectRegistration makeFlickerOverlayRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::FlickerOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::FlickerOverlayEffectDisplayName);
    registration.description =
        "Deterministic multi-envelope intensity flicker filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::FlickerOverlayEffectTags);
    registration.stageKind = render::EffectStageKind::Filter;
    registration.parameters = {
        makeFloatNumericParameter(EffectParameters::CycleRateParameterId, "Cycle Duration (sec)",
                                  render::FlickerOverlay::DefaultCycleDurationSeconds, 0.1f, 10.0f, "sec"),
        makeFlickerDepthParameter(unitIntervalDefault(render::FlickerOverlay::DefaultFlickerDepth)),
        makeDensityParameter(unitIntervalDefault(render::FlickerOverlay::DefaultDensity)),
        makeBackgroundModeParameter(EffectParameters::BackgroundModeBlack),
        makePaletteStepParameter(),
    };
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<render::FlickerOverlay>(); };
    return registration;
}

render::EffectRegistration makeComplementOverlayRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::ComplementOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::ComplementOverlayEffectDisplayName);
    registration.description = "Foreground complement remap overlay with controllable blend strength contributed by "
                               "the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::ComplementOverlayEffectTags);
    registration.stageKind = render::EffectStageKind::Filter;
    registration.parameters = {
        makeBlendAmountParameter(render::ComplementOverlay::DefaultBlendAmount),
        makeRgbOnlyParameter(render::ComplementOverlay::DefaultRgbOnly),
    };
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<render::ComplementOverlay>(); };
    return registration;
}

 bool registerModuleEffect(EffectManager& effectManager, const std::string_view sourceModule,
                                        render::EffectRegistration registration)
{
    registration.sourceModule = std::string(sourceModule);
    return effectManager.registerEffect(std::move(registration));
}

} // namespace

EffectsCoreModule::EffectsCoreModule() : Module(ModuleName, false)
{
}

EffectsCoreModule::~EffectsCoreModule() = default;

bool EffectsCoreModule::initialize(ServiceRegistry& services)
{
    if (effectManager_ == nullptr)
    {
        effectManager_ = std::make_unique<EffectManager>();
    }

    if (paletteCatalogStore_ == nullptr)
    {
        ConfigurationManager* configurationManager =
            services.find<ConfigurationManager>(ServiceRegistry::ConfigurationManagerServiceTag);
        if (configurationManager == nullptr)
        {
            return false;
        }

        paletteCatalogStore_ = std::make_unique<PaletteCatalogStore>(*configurationManager);
    }

    publishOwnedServices(services);
    return true;
}

bool EffectsCoreModule::configure(ServiceRegistry& services)
{
    if (!initialize(services))
    {
        return false;
    }

    if (paletteCatalogStore_ != nullptr && !paletteCatalogStore_->ready())
    {
        if (!paletteCatalogStore_->begin())
        {
            return false;
        }
    }

    if (!registerBuiltInPalettes(*paletteCatalogStore_))
    {
        return false;
    }

    if (effectManager_ == nullptr)
    {
        return false;
    }

    publishOwnedServices(services);

    if (!registerModuleEffect(*effectManager_, name(), makeFillRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager_, name(), makeIntensityInTimeOverlayRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager_, name(), makeWipeTravelRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager_, name(), makeColorLoopRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager_, name(), makeIntensityInSpaceOverlayRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager_, name(), makeFlickerOverlayRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager_, name(), makeComplementOverlayRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager_, name(), makeSparkleOverlayRegistration()))
    {
        return false;
    }

    if (routesRegistered_)
    {
        return true;
    }

    auto* httpConfig = services.find<lumalink::http::server::WebServerConfig>(ServiceRegistry::HttpServerConfigServiceTag);
    auto* renderingManager = services.find<RenderingManager>(ServiceRegistry::RenderingManagerServiceTag);
    auto* outputFactory = services.find<OutputFactory>(ServiceRegistry::OutputFactoryServiceTag);
    auto* sceneManager = services.find<SceneManager>(ServiceRegistry::SceneManagerServiceTag);
    auto* sceneApplicationService =
        services.find<SceneApplicationService>(ServiceRegistry::SceneApplicationServiceTag);
    auto* openApiBuilder = services.find<module::http::openapi::OpenApiBuilder>(ServiceRegistry::HttpOpenApiAccessorServiceTag);

    if (httpConfig == nullptr || renderingManager == nullptr || outputFactory == nullptr || sceneManager == nullptr ||
        sceneApplicationService == nullptr)
    {
        return false;
    }

    renderingManager->bindEffectManager(*effectManager_);
    sceneApplicationService->bindEffectManager(*effectManager_);

    if (renderingService_ == nullptr)
    {
        renderingService_ = std::make_unique<module::http::RenderingService>(*renderingManager, *outputFactory);
    }

    if (renderingController_ == nullptr)
    {
        renderingController_ = std::make_unique<module::http::RenderingController>(*renderingService_);
    }

    if (catalogController_ == nullptr)
    {
        catalogController_ = std::make_unique<module::http::CatalogController>(*effectManager_, *paletteCatalogStore_);
    }

    if (sceneController_ == nullptr)
    {
        sceneController_ = std::make_unique<module::http::SceneController>(*sceneManager, *sceneApplicationService);
    }

    routesRegistered_ = renderingController_->setup(*httpConfig, openApiBuilder) &&
                        catalogController_->setup(*httpConfig, openApiBuilder) &&
                        sceneController_->setup(*httpConfig, openApiBuilder);
    return routesRegistered_;
}

void EffectsCoreModule::shutdown(ServiceRegistry&)
{
    sceneController_.reset();
    catalogController_.reset();
    renderingController_.reset();
    renderingService_.reset();
    routesRegistered_ = false;
}

void EffectsCoreModule::publishOwnedServices(ServiceRegistry& services) const
{
    services.set(ServiceRegistry::EffectManagerServiceTag, effectManager_.get());
    services.set(ServiceRegistry::PaletteCatalogStoreServiceTag, paletteCatalogStore_.get());
    services.set(ServiceRegistry::IFindEffectRegistrationsServiceTag,
                 static_cast<IFindEffectRegistrations*>(effectManager_.get()));
    services.set(ServiceRegistry::ICreatePalettesServiceTag, static_cast<ICreatePalettes*>(paletteCatalogStore_.get()));
}

} // namespace lumalink