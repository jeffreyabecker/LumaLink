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

    lw::PixelView<lw::Color>& view() { return view_; }

    const std::vector<lw::Color>& pixels() const { return pixels_; }

  private:
    [[nodiscard]] lw::PixelView<lw::Color>::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

    [[nodiscard]] std::span<lw::PixelView<lw::Color>::ChunkType> makeChunkSpan() { return {chunks_.data(), chunks_.size()}; }

    std::vector<lw::Color> pixels_{};
    std::vector<lw::PixelView<lw::Color>::ChunkType> chunks_{};
    lw::PixelView<lw::Color> view_;
};

LumaLink::Render::EffectParameterValue makeIntValue(const int32_t value)
{
    return LumaLink::Render::EffectParameterValue{value};
}

LumaLink::Render::EffectParameterValue makeFloatValue(const float value)
{
    return LumaLink::Render::EffectParameterValue{value};
}

LumaLink::Render::EffectParameterValue makeEnumValue(const char* value)
{
    return LumaLink::Render::EffectParameterValue{std::string(value)};
}

float durationSecondsFromLegacyRate(const float legacyRate, const uint32_t millisecondsPerTick = 33U)
{
    if (!(legacyRate > 0.0f))
    {
        return 0.0f;
    }

    return 65536.0f / (legacyRate * (1000.0f / static_cast<float>(millisecondsPerTick)));
}

lw::Color scaledColor(const lw::Color& color, const uint16_t intensity)
{
    return lw::Color{
        LumaLink::Render::EffectsHelper::scaleUnitU16(color['R'], intensity),
        LumaLink::Render::EffectsHelper::scaleUnitU16(color['G'], intensity),
        LumaLink::Render::EffectsHelper::scaleUnitU16(color['B'], intensity),
        LumaLink::Render::EffectsHelper::scaleUnitU16(color['C'], intensity),
        LumaLink::Render::EffectsHelper::scaleUnitU16(color['W'], intensity),
    };
}

lw::Color blendColor(const lw::Color& foreground, const lw::Color& background, const uint16_t progress)
{
    return lw::colors::palettes::TransitionSampler<lw::Color, lw::colors::palettes::ConstantSampler<lw::Color>,
                                                   lw::colors::palettes::ConstantSampler<lw::Color>,
                                                   lw::colors::palettes::ConstantSampler<uint16_t>, uint16_t>(
        lw::colors::palettes::ConstantSampler<lw::Color>(foreground),
        lw::colors::palettes::ConstantSampler<lw::Color>(background),
        lw::colors::palettes::ConstantSampler<uint16_t>(progress))(0);
}

LumaLink::Render::EffectRenderingContext
makeTimingContext(const uint32_t positionUnits, const uint32_t renderSequence = 0U, const uint32_t tickQuantum = 1U)
{
    const uint32_t quantum = tickQuantum == 0U ? 1U : tickQuantum;
    return LumaLink::Render::EffectRenderingContext{
        .renderSequence = renderSequence,
        .tickIndex = positionUnits / quantum,
    };
}

uint16_t computeTimeOverlayLevel(const LumaLink::Render::EffectRenderingContext& timingContext, const uint32_t cycleRate,
                                 const LumaLink::Render::WaveformEngine::Waveform waveform,
                                 const float phaseOffsetFraction = 0.0f, const float phaseSkew = 0.5f,
                                 const float minimumLevel = 0.0f, const float maximumLevel = 1.0f)
{
    const LumaLink::Render::WaveformEngine::Settings settings{
        .cycleRate = LumaLink::Render::EffectsHelper::rateFromWholeUnits(static_cast<int32_t>(cycleRate)),
        .waveform = waveform,
        .phaseOffsetFraction = static_cast<uint16_t>(
            0U - LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(std::clamp(phaseOffsetFraction, 0.0f, 1.0f))),
        .phaseSkew = LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(std::clamp(phaseSkew, 0.0f, 1.0f)),
        .minimumLevel = LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(std::clamp(minimumLevel, 0.0f, 1.0f)),
        .maximumLevel = LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(std::clamp(maximumLevel, 0.0f, 1.0f)),
    };

    return LumaLink::Render::WaveformEngine::computeLevel(timingContext, settings);
}

} // namespace

void test_time_overlay_with_zero_cycle_rate_uses_maximum_level()
{
    LumaLink::Render::IntensityInTimeOverlay effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::CycleRateParameterId, makeIntValue(0)},
        {LumaLink::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(0.5f)},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::Test::makeSolidPalette(lw::Color{});
    PixelSurface surface(2);
    surface.view()[0] = lw::Color{4000, 2000, 1000, 0, 0};
    surface.view()[1] = lw::Color{4000, 2000, 1000, 0, 0};

    const LumaLink::Render::EffectRenderingContext timingContext = makeTimingContext(0U, 0U);
    (void)effect.render(surface.view(), palette, timingContext);
    const uint32_t scheduleHintTicks = effect.computeScheduleHint(timingContext);
    TEST_ASSERT_EQUAL_UINT32(1U, scheduleHintTicks);

    const lw::Color expected =
        scaledColor(lw::Color{4000, 2000, 1000, 0, 0}, LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.5f));
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
    TEST_ASSERT_TRUE(surface.pixels()[1] == expected);
}

void test_time_overlay_pulse_waveform_obeys_phase_skew_gate()
{
    LumaLink::Render::IntensityInTimeOverlay effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {LumaLink::Render::EffectsHelper::PhaseSkewParameterId, makeFloatValue(0.25f)},
        {LumaLink::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::WaveformPulse.data())},
        {LumaLink::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.0f)},
        {LumaLink::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(1.0f)},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::Test::makeSolidPalette(lw::Color{});
    PixelSurface earlySurface(1);
    PixelSurface lateSurface(1);
    earlySurface.view()[0] = lw::Color{5000, 0, 0, 0, 0};
    lateSurface.view()[0] = lw::Color{5000, 0, 0, 0, 0};

    (void)effect.render(earlySurface.view(), palette, makeTimingContext(200U, 200U));
    (void)effect.render(lateSurface.view(), palette, makeTimingContext(300U, 300U));

    const lw::Color foreground{5000, 0, 0, 0, 0};
    const lw::Color background{};
    const lw::Color expectedEarly =
        blendColor(foreground, background,
                   computeTimeOverlayLevel(makeTimingContext(200U, 200U), 1000U,
                                           LumaLink::Render::WaveformEngine::Waveform::Pulse, 0.0f, 0.25f));
    const lw::Color expectedLate =
        blendColor(foreground, background,
                   computeTimeOverlayLevel(makeTimingContext(300U, 300U), 1000U,
                                           LumaLink::Render::WaveformEngine::Waveform::Pulse, 0.0f, 0.25f));
    TEST_ASSERT_TRUE(earlySurface.pixels()[0] == expectedEarly);
    TEST_ASSERT_TRUE(lateSurface.pixels()[0] == expectedLate);
}

void test_time_overlay_phase_offset_shifts_pulse_window()
{
    LumaLink::Render::IntensityInTimeOverlay effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {LumaLink::Render::EffectsHelper::PhaseOffsetFractionParameterId, makeFloatValue(0.75f)},
        {LumaLink::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::WaveformPulse.data())},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::Test::makeSolidPalette(lw::Color{});
    PixelSurface startSurface(1);
    PixelSurface halfSurface(1);
    startSurface.view()[0] = lw::Color{6000, 0, 0, 0, 0};
    halfSurface.view()[0] = lw::Color{6000, 0, 0, 0, 0};

    (void)effect.render(startSurface.view(), palette, makeTimingContext(0U, 0U));
    (void)effect.render(halfSurface.view(), palette, makeTimingContext(500U, 500U));

    const lw::Color foreground{6000, 0, 0, 0, 0};
    const lw::Color background{};
    const lw::Color expectedStart =
        blendColor(foreground, background,
                   computeTimeOverlayLevel(makeTimingContext(0U, 0U), 1000U,
                                           LumaLink::Render::WaveformEngine::Waveform::Pulse, 0.75f));
    const lw::Color expectedHalf =
        blendColor(foreground, background,
                   computeTimeOverlayLevel(makeTimingContext(500U, 500U), 1000U,
                                           LumaLink::Render::WaveformEngine::Waveform::Pulse, 0.75f));
    TEST_ASSERT_TRUE(startSurface.pixels()[0] == expectedStart);
    TEST_ASSERT_TRUE(halfSurface.pixels()[0] == expectedHalf);
}

void test_time_overlay_equal_relative_cycle_progress_matches_across_scaled_cycle_spans()
{
    LumaLink::Render::IntensityInTimeOverlay fastEffect{};
    LumaLink::Render::IntensityInTimeOverlay slowEffect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> fastParameters = {
        {LumaLink::Render::EffectsHelper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {LumaLink::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::WaveformTriangle.data())},
    };
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> slowParameters = {
        {LumaLink::Render::EffectsHelper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(2000.0f))},
        {LumaLink::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::WaveformTriangle.data())},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    fastEffect.setParameters(fastParameters, parameterContext);
    slowEffect.setParameters(slowParameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::Test::makeSolidPalette(lw::Color{});
    PixelSurface fastSurface(1);
    PixelSurface slowSurface(1);
    fastSurface.view()[0] = lw::Color{7000, 1000, 0, 0, 0};
    slowSurface.view()[0] = lw::Color{7000, 1000, 0, 0, 0};

    // Equal phase under the tick-increment model: 4*1000 == 2*2000.
    (void)fastEffect.render(fastSurface.view(), palette, makeTimingContext(4U, 4U));
    (void)slowEffect.render(slowSurface.view(), palette, makeTimingContext(2U, 2U));

    TEST_ASSERT_TRUE(fastSurface.pixels()[0] == slowSurface.pixels()[0]);
}

void test_time_overlay_matches_equal_tick_position_across_different_tick_quanta()
{
    LumaLink::Render::IntensityInTimeOverlay fineTickEffect{};
    LumaLink::Render::IntensityInTimeOverlay coarseTickEffect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {LumaLink::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::WaveformTriangle.data())},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    fineTickEffect.setParameters(parameters, parameterContext);
    coarseTickEffect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::Test::makeSolidPalette(lw::Color{});
    PixelSurface fastSurface(1);
    PixelSurface coarseSurface(1);
    fastSurface.view()[0] = lw::Color{7000, 1000, 0, 0, 0};
    coarseSurface.view()[0] = lw::Color{7000, 1000, 0, 0, 0};

    (void)fineTickEffect.render(fastSurface.view(), palette, makeTimingContext(250U, 250U, 1U));
    (void)coarseTickEffect.render(coarseSurface.view(), palette, makeTimingContext(1250U, 50U, 5U));

    TEST_ASSERT_TRUE(fastSurface.pixels()[0] == coarseSurface.pixels()[0]);
}

void test_time_overlay_minimum_and_maximum_levels_bound_output()
{
    LumaLink::Render::IntensityInTimeOverlay effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {LumaLink::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::WaveformPulse.data())},
        {LumaLink::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.25f)},
        {LumaLink::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(0.75f)},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::Test::makeSolidPalette(lw::Color{});
    PixelSurface highSurface(1);
    PixelSurface lowSurface(1);
    highSurface.view()[0] = lw::Color{8000, 0, 0, 0, 0};
    lowSurface.view()[0] = lw::Color{8000, 0, 0, 0, 0};

    (void)effect.render(highSurface.view(), palette, makeTimingContext(0U, 0U));
    (void)effect.render(lowSurface.view(), palette, makeTimingContext(500U, 500U));

    TEST_ASSERT_TRUE(highSurface.pixels()[0] ==
                     blendColor(lw::Color{8000, 0, 0, 0, 0}, lw::Color{},
                                LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.75f)));
    TEST_ASSERT_TRUE(lowSurface.pixels()[0] ==
                     blendColor(lw::Color{8000, 0, 0, 0, 0}, lw::Color{},
                                LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.25f)));
}

void test_time_overlay_uses_background_mode_for_high_phase_output()
{
    LumaLink::Render::IntensityInTimeOverlay effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {LumaLink::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::WaveformPulse.data())},
        {LumaLink::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::BackgroundModeWhite.data())},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::Test::makeSolidPalette(lw::Color{});
    PixelSurface surface(1);
    surface.view()[0] = lw::Color{6000, 2000, 0, 0, 0};

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    const lw::Color expected = blendColor(
        lw::Color{6000, 2000, 0, 0, 0},
        lw::Color{lw::Color::MaxComponent, lw::Color::MaxComponent, lw::Color::MaxComponent, 0, 0},
        computeTimeOverlayLevel(makeTimingContext(0U, 0U), 1000U, LumaLink::Render::WaveformEngine::Waveform::Pulse));
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
}

void test_time_overlay_interpolates_between_foreground_and_fill_background()
{
    LumaLink::Render::IntensityInTimeOverlay effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::CycleRateParameterId, makeIntValue(0)},
        {LumaLink::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(0.5f)},
        {LumaLink::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::BackgroundModeFill.data())},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette =
        LumaLink::RuntimePalette::parse(LumaLink::makeFullRangeStopPaletteSource("000000", "00FF00").c_str());
    PixelSurface surface(1);
    surface.view()[0] = lw::Color{6000, 0, 0, 0, 0};

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    const lw::Color background = lw::colors::palettes::samplePaletteAt<lw::Color>(palette.stops(), 0U, {});
    const lw::Color expected = blendColor(lw::Color{6000, 0, 0, 0, 0}, background,
                                          LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.5f));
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
    return LumaLink::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}