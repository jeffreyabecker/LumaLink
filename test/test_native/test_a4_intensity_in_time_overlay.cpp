#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <algorithm>
#include <span>
#include <vector>

#include "ColorTypes.h"
#include "render/EffectParameters.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/IntensityInTimeOverlay.h"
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

uint16_t computeTimeOverlayLevel(const PicoLED::Render::EffectRenderingContext& timingContext, const uint32_t cycleRate,
                                 const PicoLED::Render::WaveformEngine::Waveform waveform,
                                 const float phaseOffsetFraction = 0.0f, const float phaseSkew = 0.5f,
                                 const float minimumLevel = 0.0f, const float maximumLevel = 1.0f)
{
    const PicoLED::Render::WaveformEngine::Settings settings{
        .cycleRate = PicoLED::Render::EffectsHelper::rateFromWholeUnits(static_cast<int32_t>(cycleRate)),
        .waveform = waveform,
        .phaseOffsetFraction = static_cast<uint16_t>(
            0U - PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(std::clamp(phaseOffsetFraction, 0.0f, 1.0f))),
        .phaseSkew = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(std::clamp(phaseSkew, 0.0f, 1.0f)),
        .minimumLevel = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(std::clamp(minimumLevel, 0.0f, 1.0f)),
        .maximumLevel = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(std::clamp(maximumLevel, 0.0f, 1.0f)),
    };

    return PicoLED::Render::WaveformEngine::computeLevel(timingContext, settings);
}

} // namespace

void test_time_overlay_with_zero_cycle_rate_uses_maximum_level()
{
    PicoLED::Render::IntensityInTimeOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleRateParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(0.5f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface surface(2);
    surface.view()[0] = PicoLED::Color{4000, 2000, 1000, 0, 0};
    surface.view()[1] = PicoLED::Color{4000, 2000, 1000, 0, 0};

    const PicoLED::Render::EffectRenderingContext timingContext = makeTimingContext(0U, 0U);
    (void)effect.render(surface.view(), palette, timingContext);
    const uint32_t scheduleHintTicks = effect.computeScheduleHint(timingContext);
    TEST_ASSERT_EQUAL_UINT32(1U, scheduleHintTicks);

    const PicoLED::Color expected = scaledColor(PicoLED::Color{4000, 2000, 1000, 0, 0},
                                                PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.5f));
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
    TEST_ASSERT_TRUE(surface.pixels()[1] == expected);
}

void test_time_overlay_pulse_waveform_obeys_phase_skew_gate()
{
    PicoLED::Render::IntensityInTimeOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {PicoLED::Render::EffectsHelper::PhaseSkewParameterId, makeFloatValue(0.25f)},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformPulse.data())},
        {PicoLED::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(1.0f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface earlySurface(1);
    PixelSurface lateSurface(1);
    earlySurface.view()[0] = PicoLED::Color{5000, 0, 0, 0, 0};
    lateSurface.view()[0] = PicoLED::Color{5000, 0, 0, 0, 0};

    (void)effect.render(earlySurface.view(), palette, makeTimingContext(200U, 200U));
    (void)effect.render(lateSurface.view(), palette, makeTimingContext(300U, 300U));

    const PicoLED::Color foreground{5000, 0, 0, 0, 0};
    const PicoLED::Color background{};
    const PicoLED::Color expectedEarly =
        blendColor(foreground, background,
                   computeTimeOverlayLevel(makeTimingContext(200U, 200U), 1000U,
                                           PicoLED::Render::WaveformEngine::Waveform::Pulse, 0.0f, 0.25f));
    const PicoLED::Color expectedLate =
        blendColor(foreground, background,
                   computeTimeOverlayLevel(makeTimingContext(300U, 300U), 1000U,
                                           PicoLED::Render::WaveformEngine::Waveform::Pulse, 0.0f, 0.25f));
    TEST_ASSERT_TRUE(earlySurface.pixels()[0] == expectedEarly);
    TEST_ASSERT_TRUE(lateSurface.pixels()[0] == expectedLate);
}

void test_time_overlay_phase_offset_shifts_pulse_window()
{
    PicoLED::Render::IntensityInTimeOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {PicoLED::Render::EffectsHelper::PhaseOffsetFractionParameterId, makeFloatValue(0.75f)},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformPulse.data())},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface startSurface(1);
    PixelSurface halfSurface(1);
    startSurface.view()[0] = PicoLED::Color{6000, 0, 0, 0, 0};
    halfSurface.view()[0] = PicoLED::Color{6000, 0, 0, 0, 0};

    (void)effect.render(startSurface.view(), palette, makeTimingContext(0U, 0U));
    (void)effect.render(halfSurface.view(), palette, makeTimingContext(500U, 500U));

    const PicoLED::Color foreground{6000, 0, 0, 0, 0};
    const PicoLED::Color background{};
    const PicoLED::Color expectedStart =
        blendColor(foreground, background,
                   computeTimeOverlayLevel(makeTimingContext(0U, 0U), 1000U,
                                           PicoLED::Render::WaveformEngine::Waveform::Pulse, 0.75f));
    const PicoLED::Color expectedHalf =
        blendColor(foreground, background,
                   computeTimeOverlayLevel(makeTimingContext(500U, 500U), 1000U,
                                           PicoLED::Render::WaveformEngine::Waveform::Pulse, 0.75f));
    TEST_ASSERT_TRUE(startSurface.pixels()[0] == expectedStart);
    TEST_ASSERT_TRUE(halfSurface.pixels()[0] == expectedHalf);
}

void test_time_overlay_equal_relative_cycle_progress_matches_across_scaled_cycle_spans()
{
    PicoLED::Render::IntensityInTimeOverlay fastEffect{};
    PicoLED::Render::IntensityInTimeOverlay slowEffect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> fastParameters = {
        {PicoLED::Render::EffectsHelper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformTriangle.data())},
    };
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> slowParameters = {
        {PicoLED::Render::EffectsHelper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(2000.0f))},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformTriangle.data())},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    fastEffect.setParameters(fastParameters, parameterContext);
    slowEffect.setParameters(slowParameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface fastSurface(1);
    PixelSurface slowSurface(1);
    fastSurface.view()[0] = PicoLED::Color{7000, 1000, 0, 0, 0};
    slowSurface.view()[0] = PicoLED::Color{7000, 1000, 0, 0, 0};

    // Equal phase under the tick-increment model: 4*1000 == 2*2000.
    (void)fastEffect.render(fastSurface.view(), palette, makeTimingContext(4U, 4U));
    (void)slowEffect.render(slowSurface.view(), palette, makeTimingContext(2U, 2U));

    TEST_ASSERT_TRUE(fastSurface.pixels()[0] == slowSurface.pixels()[0]);
}

void test_time_overlay_matches_equal_tick_position_across_different_tick_quanta()
{
    PicoLED::Render::IntensityInTimeOverlay fineTickEffect{};
    PicoLED::Render::IntensityInTimeOverlay coarseTickEffect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformTriangle.data())},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    fineTickEffect.setParameters(parameters, parameterContext);
    coarseTickEffect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface fastSurface(1);
    PixelSurface coarseSurface(1);
    fastSurface.view()[0] = PicoLED::Color{7000, 1000, 0, 0, 0};
    coarseSurface.view()[0] = PicoLED::Color{7000, 1000, 0, 0, 0};

    (void)fineTickEffect.render(fastSurface.view(), palette, makeTimingContext(250U, 250U, 1U));
    (void)coarseTickEffect.render(coarseSurface.view(), palette, makeTimingContext(1250U, 50U, 5U));

    TEST_ASSERT_TRUE(fastSurface.pixels()[0] == coarseSurface.pixels()[0]);
}

void test_time_overlay_minimum_and_maximum_levels_bound_output()
{
    PicoLED::Render::IntensityInTimeOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformPulse.data())},
        {PicoLED::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.25f)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(0.75f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface highSurface(1);
    PixelSurface lowSurface(1);
    highSurface.view()[0] = PicoLED::Color{8000, 0, 0, 0, 0};
    lowSurface.view()[0] = PicoLED::Color{8000, 0, 0, 0, 0};

    (void)effect.render(highSurface.view(), palette, makeTimingContext(0U, 0U));
    (void)effect.render(lowSurface.view(), palette, makeTimingContext(500U, 500U));

    TEST_ASSERT_TRUE(highSurface.pixels()[0] ==
                     blendColor(PicoLED::Color{8000, 0, 0, 0, 0}, PicoLED::Color{},
                                PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.75f)));
    TEST_ASSERT_TRUE(lowSurface.pixels()[0] ==
                     blendColor(PicoLED::Color{8000, 0, 0, 0, 0}, PicoLED::Color{},
                                PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.25f)));
}

void test_time_overlay_uses_background_mode_for_high_phase_output()
{
    PicoLED::Render::IntensityInTimeOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformPulse.data())},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeWhite.data())},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface surface(1);
    surface.view()[0] = PicoLED::Color{6000, 2000, 0, 0, 0};

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    const PicoLED::Color expected = blendColor(
        PicoLED::Color{6000, 2000, 0, 0, 0},
        PicoLED::Color{PicoLED::Color::MaxComponent, PicoLED::Color::MaxComponent, PicoLED::Color::MaxComponent, 0, 0},
        computeTimeOverlayLevel(makeTimingContext(0U, 0U), 1000U, PicoLED::Render::WaveformEngine::Waveform::Pulse));
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
}

void test_time_overlay_interpolates_between_foreground_and_fill_background()
{
    PicoLED::Render::IntensityInTimeOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleRateParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeFill.data())},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette =
        PicoLED::RuntimePalette::parse(PicoLED::makeFullRangeStopPaletteSource("000000", "00FF00").c_str());
    PixelSurface surface(1);
    surface.view()[0] = PicoLED::Color{6000, 0, 0, 0, 0};

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    const PicoLED::Color background = lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), 0U, {});
    const PicoLED::Color expected = blendColor(PicoLED::Color{6000, 0, 0, 0, 0}, background,
                                               PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.5f));
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_time_overlay_with_zero_cycle_rate_uses_maximum_level);
    RUN_TEST(test_time_overlay_pulse_waveform_obeys_phase_skew_gate);
    RUN_TEST(test_time_overlay_phase_offset_shifts_pulse_window);
    RUN_TEST(test_time_overlay_equal_relative_cycle_progress_matches_across_scaled_cycle_spans);
    RUN_TEST(test_time_overlay_matches_equal_tick_position_across_different_tick_quanta);
    RUN_TEST(test_time_overlay_minimum_and_maximum_levels_bound_output);
    RUN_TEST(test_time_overlay_uses_background_mode_for_high_phase_output);
    RUN_TEST(test_time_overlay_interpolates_between_foreground_and_fill_background);
    return UNITY_END();
}

int run_test_a4_intensity_in_time_overlay()
{
    return PicoLED::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}