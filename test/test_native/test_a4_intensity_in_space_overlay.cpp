#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <algorithm>
#include <span>
#include <vector>

#include "ColorTypes.h"
#include "render/EffectParameters.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/IntensityInSpaceOverlay.h"
#include "render/PaletteDefinitions.h"
#include "render/WaveformEngine.h"
#include "TestPaletteFactories.h"

namespace
{

class PixelSurface
{
  public:
    explicit PixelSurface(const size_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

    PicoLED::PixelView& view() { return view_; }

    const std::vector<PicoLED::Color>& pixels() const { return pixels_; }

  private:
    [[nodiscard]] PicoLED::PixelView::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

    [[nodiscard]] std::span<PicoLED::PixelView::ChunkType> makeChunkSpan() { return {chunks_.data(), chunks_.size()}; }

    std::vector<PicoLED::Color> pixels_{};
    std::vector<PicoLED::PixelView::ChunkType> chunks_{};
    PicoLED::PixelView view_;
};

PicoLED::Render::EffectParameterValue makeIntValue(const int32_t value)
{
    return PicoLED::Render::EffectParameterValue{value};
}

PicoLED::Render::EffectParameterValue makeFloatValue(const float value)
{
    return PicoLED::Render::EffectParameterValue{value};
}

PicoLED::Render::EffectParameterValue makeEnumValue(const char* value)
{
    return PicoLED::Render::EffectParameterValue{std::string(value)};
}

float durationSecondsFromLegacyRate(const float legacyRate, const uint32_t millisecondsPerTick = 33U)
{
    if (!(legacyRate > 0.0f))
    {
        return 0.0f;
    }

    return 65536.0f / (legacyRate * (1000.0f / static_cast<float>(millisecondsPerTick)));
}

PicoLED::Color scaledColor(const PicoLED::Color& color, const uint16_t intensity)
{
    return PicoLED::Color{
        PicoLED::Render::EffectsHelper::scaleUnitU16(color['R'], intensity),
        PicoLED::Render::EffectsHelper::scaleUnitU16(color['G'], intensity),
        PicoLED::Render::EffectsHelper::scaleUnitU16(color['B'], intensity),
        PicoLED::Render::EffectsHelper::scaleUnitU16(color['C'], intensity),
        PicoLED::Render::EffectsHelper::scaleUnitU16(color['W'], intensity),
    };
}

void fillSurface(PixelSurface& surface, const PicoLED::Color& color)
{
    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        surface.view()[index] = color;
    }
}

PicoLED::Color blendColor(const PicoLED::Color& foreground, const PicoLED::Color& background, const uint16_t progress)
{
    return lw::colors::palettes::TransitionSampler<PicoLED::Color,
                                                   lw::colors::palettes::ConstantSampler<PicoLED::Color>,
                                                   lw::colors::palettes::ConstantSampler<PicoLED::Color>,
                                                   lw::colors::palettes::ConstantSampler<uint16_t>, uint16_t>(
        lw::colors::palettes::ConstantSampler<PicoLED::Color>(foreground),
        lw::colors::palettes::ConstantSampler<PicoLED::Color>(background),
        lw::colors::palettes::ConstantSampler<uint16_t>(progress))(0);
}

PicoLED::Render::EffectRenderingContext
makeTimingContext(const uint32_t positionUnits, const uint32_t renderSequence = 0U, const uint32_t tickQuantum = 1U)
{
    const uint32_t quantum = tickQuantum == 0U ? 1U : tickQuantum;
    return PicoLED::Render::EffectRenderingContext{
        .renderSequence = renderSequence,
        .tickIndex = positionUnits / quantum,
    };
}

uint16_t computeSpaceOverlayLevel(const std::size_t pixelIndex, const std::size_t pixelCount,
                                  const PicoLED::Render::EffectRenderingContext& timingContext,
                                  const uint32_t phaseRate, const PicoLED::Render::WaveformEngine::Waveform waveform,
                                  const float phaseOffsetFraction = 0.0f, const float minimumLevel = 0.0f,
                                  const float maximumLevel = 1.0f)
{
    const uint16_t spatialPhase =
        pixelCount <= 1U ? 0U
                         : PicoLED::Render::EffectsHelper::scaleRatioToU16(static_cast<uint32_t>(pixelIndex),
                                                                           static_cast<uint32_t>(pixelCount));
    const uint16_t animatedPhase = phaseRate == 0U
                                       ? 0U
                                       : PicoLED::Render::EffectsHelper::computeTickCyclePhaseU16(
                                             timingContext, PicoLED::Render::EffectsHelper::rateFromWholeUnits(
                                                               static_cast<int32_t>(phaseRate)));

    const PicoLED::Render::WaveformEngine::Settings settings{
        .cycleRate = PicoLED::Render::EffectsHelper::rateFromRawValue(65536),
        .waveform = waveform,
        .phaseOffsetFraction = static_cast<uint16_t>(
            0U - PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(std::clamp(phaseOffsetFraction, 0.0f, 1.0f))),
        .phaseSkew = PicoLED::Render::WaveformEngine::SymmetricPhaseSkewValue,
        .minimumLevel = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(std::clamp(minimumLevel, 0.0f, 1.0f)),
        .maximumLevel = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(std::clamp(maximumLevel, 0.0f, 1.0f)),
    };

    return PicoLED::Render::WaveformEngine::computeLevelForPhase(
        static_cast<PicoLED::Render::WaveformEngine::waveform_value_t>(spatialPhase + animatedPhase), settings);
}

} // namespace

void test_space_overlay_with_constant_levels_applies_uniform_scaling()
{
    PicoLED::Render::IntensityInSpaceOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::DriftRateParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(0.5f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface surface(4);
    fillSurface(surface, PicoLED::Color{4000, 1000, 0, 0, 0});

    const PicoLED::Render::EffectRenderingContext timingContext = makeTimingContext(0U, 0U);
    (void)effect.render(surface.view(), palette, timingContext);
    const uint32_t scheduleHintTicks = effect.computeScheduleHint(timingContext);
    TEST_ASSERT_EQUAL_UINT32(1U, scheduleHintTicks);

    const PicoLED::Color expected =
        scaledColor(PicoLED::Color{4000, 1000, 0, 0, 0}, PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.5f));
    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == expected);
    }
}

void test_space_overlay_phase_offset_moves_triangle_low_point_across_segment()
{
    PicoLED::Render::IntensityInSpaceOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::DriftRateParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::PhaseOffsetFractionParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformTriangle.data())},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface surface(2);
    fillSurface(surface, PicoLED::Color{5000, 0, 0, 0, 0});

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    const PicoLED::Color foreground{5000, 0, 0, 0, 0};
    const PicoLED::Color background{};
    const PicoLED::Color expected0 =
        blendColor(foreground, background,
                   computeSpaceOverlayLevel(0U, 2U, makeTimingContext(0U, 0U), 0U,
                                            PicoLED::Render::WaveformEngine::Waveform::Triangle, 0.5f));
    const PicoLED::Color expected1 =
        blendColor(foreground, background,
                   computeSpaceOverlayLevel(1U, 2U, makeTimingContext(0U, 0U), 0U,
                                            PicoLED::Render::WaveformEngine::Waveform::Triangle, 0.5f));
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected0);
    TEST_ASSERT_TRUE(surface.pixels()[1] == expected1);
}

void test_space_overlay_phase_rate_animates_spatial_pattern()
{
    PicoLED::Render::IntensityInSpaceOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::DriftRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformPulse.data())},
        {PicoLED::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(1.0f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface earlySurface(4);
    PixelSurface lateSurface(4);
    fillSurface(earlySurface, PicoLED::Color{3000, 0, 0, 0, 0});
    fillSurface(lateSurface, PicoLED::Color{3000, 0, 0, 0, 0});

    (void)effect.render(earlySurface.view(), palette, makeTimingContext(0U, 0U));
    (void)effect.render(lateSurface.view(), palette, makeTimingContext(500U, 500U));

    const PicoLED::Color foreground{3000, 0, 0, 0, 0};
    const PicoLED::Color background{};
    const PicoLED::Color expectedEarly =
        blendColor(foreground, background,
                   computeSpaceOverlayLevel(1U, 4U, makeTimingContext(0U, 0U), 1000U,
                                            PicoLED::Render::WaveformEngine::Waveform::Pulse));
    const PicoLED::Color expectedLate =
        blendColor(foreground, background,
                   computeSpaceOverlayLevel(1U, 4U, makeTimingContext(500U, 500U), 1000U,
                                            PicoLED::Render::WaveformEngine::Waveform::Pulse));
    TEST_ASSERT_TRUE(earlySurface.pixels()[1] == expectedEarly);
    TEST_ASSERT_TRUE(lateSurface.pixels()[1] == expectedLate);
}

void test_space_overlay_uses_background_mode_for_high_points()
{
    PicoLED::Render::IntensityInSpaceOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::DriftRateParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::PhaseOffsetFractionParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeWhite.data())},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformTriangle.data())},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface surface(2);
    fillSurface(surface, PicoLED::Color{5000, 0, 0, 0, 0});

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    const PicoLED::Color foreground{5000, 0, 0, 0, 0};
    const PicoLED::Color background{PicoLED::Color::MaxComponent, PicoLED::Color::MaxComponent,
                                    PicoLED::Color::MaxComponent, 0, 0};
    const PicoLED::Color expected0 =
        blendColor(foreground, background,
                   computeSpaceOverlayLevel(0U, 2U, makeTimingContext(0U, 0U), 0U,
                                            PicoLED::Render::WaveformEngine::Waveform::Triangle, 0.5f));
    const PicoLED::Color expected1 =
        blendColor(foreground, background,
                   computeSpaceOverlayLevel(1U, 2U, makeTimingContext(0U, 0U), 0U,
                                            PicoLED::Render::WaveformEngine::Waveform::Triangle, 0.5f));
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected0);
    TEST_ASSERT_TRUE(surface.pixels()[1] == expected1);
}

void test_space_overlay_interpolates_against_fill_background()
{
    PicoLED::Render::IntensityInSpaceOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::DriftRateParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeFill.data())},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette =
        PicoLED::RuntimePalette::parse(PicoLED::makeFullRangeStopPaletteSource("000000", "00FF00").c_str());
    PixelSurface surface(1);
    fillSurface(surface, PicoLED::Color{4000, 0, 0, 0, 0});

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    const PicoLED::Color background = lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), 0U, {});
    const PicoLED::Color expected = blendColor(PicoLED::Color{4000, 0, 0, 0, 0}, background,
                                               PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.5f));
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_space_overlay_with_constant_levels_applies_uniform_scaling);
    RUN_TEST(test_space_overlay_phase_offset_moves_triangle_low_point_across_segment);
    RUN_TEST(test_space_overlay_phase_rate_animates_spatial_pattern);
    RUN_TEST(test_space_overlay_uses_background_mode_for_high_points);
    RUN_TEST(test_space_overlay_interpolates_against_fill_background);
    return UNITY_END();
}

int run_test_a4_intensity_in_space_overlay()
{
    return PicoLED::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
