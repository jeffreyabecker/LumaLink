#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <algorithm>
#include <span>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "render/EffectParameters.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/IntensityInSpaceOverlay.h"
#include "kernel/PaletteCatalogStore.h"
#include "modules/effects_core/firmware/effects/WaveformEngine.h"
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

lumalink::render::EffectParameterValue makeIntValue(const int32_t value)
{
    return lumalink::render::EffectParameterValue{value};
}

lumalink::render::EffectParameterValue makeFloatValue(const float value)
{
    return lumalink::render::EffectParameterValue{value};
}

lumalink::render::EffectParameterValue makeEnumValue(const char* value)
{
    return lumalink::render::EffectParameterValue{std::string(value)};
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
        lumalink::render::effects_helper::scaleUnitU16(color['R'], intensity),
        lumalink::render::effects_helper::scaleUnitU16(color['G'], intensity),
        lumalink::render::effects_helper::scaleUnitU16(color['B'], intensity),
        lumalink::render::effects_helper::scaleUnitU16(color['C'], intensity),
        lumalink::render::effects_helper::scaleUnitU16(color['W'], intensity),
    };
}

void fillSurface(PixelSurface& surface, const lw::Color& color)
{
    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        surface.view()[index] = color;
    }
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

lumalink::render::EffectRenderingContext
makeTimingContext(const uint32_t positionUnits, const uint32_t renderSequence = 0U, const uint32_t tickQuantum = 1U)
{
    const uint32_t quantum = tickQuantum == 0U ? 1U : tickQuantum;
    return lumalink::render::EffectRenderingContext{
        .renderSequence = renderSequence,
        .tickIndex = positionUnits / quantum,
    };
}

uint16_t computeSpaceOverlayLevel(const std::size_t pixelIndex, const std::size_t pixelCount,
                                  const lumalink::render::EffectRenderingContext& timingContext,
                                  const uint32_t phaseRate, const lumalink::render::waveform_engine::Waveform waveform,
                                  const float phaseOffsetFraction = 0.0f, const float minimumLevel = 0.0f,
                                  const float maximumLevel = 1.0f)
{
    const uint16_t spatialPhase =
        pixelCount <= 1U ? 0U
                         : lumalink::render::effects_helper::scaleRatioToU16(static_cast<uint32_t>(pixelIndex),
                                                                           static_cast<uint32_t>(pixelCount));
    const uint16_t animatedPhase =
        phaseRate == 0U
            ? 0U
            : lumalink::render::effects_helper::computeTickCyclePhaseU16(
                  timingContext, lumalink::render::effects_helper::rateFromWholeUnits(static_cast<int32_t>(phaseRate)));

    const lumalink::render::waveform_engine::Settings settings{
        .cycleRate = lumalink::render::effects_helper::rateFromRawValue(65536),
        .waveform = waveform,
        .phaseOffsetFraction = static_cast<uint16_t>(
            0U - lumalink::render::effects_helper::sanitizeUnitIntervalU16(std::clamp(phaseOffsetFraction, 0.0f, 1.0f))),
        .phaseSkew = lumalink::render::waveform_engine::SymmetricPhaseSkewValue,
        .minimumLevel = lumalink::render::effects_helper::sanitizeUnitIntervalU16(std::clamp(minimumLevel, 0.0f, 1.0f)),
        .maximumLevel = lumalink::render::effects_helper::sanitizeUnitIntervalU16(std::clamp(maximumLevel, 0.0f, 1.0f)),
    };

    return lumalink::render::waveform_engine::computeLevelForPhase(
        static_cast<lumalink::render::waveform_engine::waveform_value_t>(spatialPhase + animatedPhase), settings);
}

} // namespace

void test_space_overlay_with_constant_levels_applies_uniform_scaling()
{
    lumalink::render::IntensityInSpaceOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::DriftRateParameterId, makeIntValue(0)},
        {lumalink::render::effects_helper::MinimumLevelParameterId, makeFloatValue(0.5f)},
        {lumalink::render::effects_helper::MaximumLevelParameterId, makeFloatValue(0.5f)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{});
    PixelSurface surface(4);
    fillSurface(surface, lw::Color{4000, 1000, 0, 0, 0});

    const lumalink::render::EffectRenderingContext timingContext = makeTimingContext(0U, 0U);
    (void)effect.render(surface.view(), palette, timingContext);
    const uint32_t scheduleHintTicks = effect.computeScheduleHint(timingContext);
    TEST_ASSERT_EQUAL_UINT32(1U, scheduleHintTicks);

    const lw::Color expected =
        scaledColor(lw::Color{4000, 1000, 0, 0, 0}, lumalink::render::effects_helper::sanitizeUnitIntervalU16(0.5f));
    for (const lw::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == expected);
    }
}

void test_space_overlay_phase_offset_moves_triangle_low_point_across_segment()
{
    lumalink::render::IntensityInSpaceOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::DriftRateParameterId, makeIntValue(0)},
        {lumalink::render::effects_helper::PhaseOffsetFractionParameterId, makeFloatValue(0.5f)},
        {lumalink::render::effects_helper::MinimumLevelParameterId, makeFloatValue(0.0f)},
        {lumalink::render::effects_helper::MaximumLevelParameterId, makeFloatValue(1.0f)},
        {lumalink::render::effects_helper::WaveformParameterId,
         makeEnumValue(lumalink::render::effects_helper::WaveformTriangle.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{});
    PixelSurface surface(2);
    fillSurface(surface, lw::Color{5000, 0, 0, 0, 0});

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    const lw::Color foreground{5000, 0, 0, 0, 0};
    const lw::Color background{};
    const lw::Color expected0 =
        blendColor(foreground, background,
                   computeSpaceOverlayLevel(0U, 2U, makeTimingContext(0U, 0U), 0U,
                                            lumalink::render::waveform_engine::Waveform::Triangle, 0.5f));
    const lw::Color expected1 =
        blendColor(foreground, background,
                   computeSpaceOverlayLevel(1U, 2U, makeTimingContext(0U, 0U), 0U,
                                            lumalink::render::waveform_engine::Waveform::Triangle, 0.5f));
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected0);
    TEST_ASSERT_TRUE(surface.pixels()[1] == expected1);
}

void test_space_overlay_phase_rate_animates_spatial_pattern()
{
    lumalink::render::IntensityInSpaceOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::DriftRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {lumalink::render::effects_helper::WaveformParameterId,
         makeEnumValue(lumalink::render::effects_helper::WaveformPulse.data())},
        {lumalink::render::effects_helper::MinimumLevelParameterId, makeFloatValue(0.0f)},
        {lumalink::render::effects_helper::MaximumLevelParameterId, makeFloatValue(1.0f)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{});
    PixelSurface earlySurface(4);
    PixelSurface lateSurface(4);
    fillSurface(earlySurface, lw::Color{3000, 0, 0, 0, 0});
    fillSurface(lateSurface, lw::Color{3000, 0, 0, 0, 0});

    (void)effect.render(earlySurface.view(), palette, makeTimingContext(0U, 0U));
    (void)effect.render(lateSurface.view(), palette, makeTimingContext(500U, 500U));

    const lw::Color foreground{3000, 0, 0, 0, 0};
    const lw::Color background{};
    const lw::Color expectedEarly =
        blendColor(foreground, background,
                   computeSpaceOverlayLevel(1U, 4U, makeTimingContext(0U, 0U), 1000U,
                                            lumalink::render::waveform_engine::Waveform::Pulse));
    const lw::Color expectedLate =
        blendColor(foreground, background,
                   computeSpaceOverlayLevel(1U, 4U, makeTimingContext(500U, 500U), 1000U,
                                            lumalink::render::waveform_engine::Waveform::Pulse));
    TEST_ASSERT_TRUE(earlySurface.pixels()[1] == expectedEarly);
    TEST_ASSERT_TRUE(lateSurface.pixels()[1] == expectedLate);
}

void test_space_overlay_uses_background_mode_for_high_points()
{
    lumalink::render::IntensityInSpaceOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::DriftRateParameterId, makeIntValue(0)},
        {lumalink::render::effects_helper::PhaseOffsetFractionParameterId, makeFloatValue(0.5f)},
        {lumalink::render::effects_helper::MinimumLevelParameterId, makeFloatValue(0.0f)},
        {lumalink::render::effects_helper::MaximumLevelParameterId, makeFloatValue(1.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeWhite.data())},
        {lumalink::render::effects_helper::WaveformParameterId,
         makeEnumValue(lumalink::render::effects_helper::WaveformTriangle.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{});
    PixelSurface surface(2);
    fillSurface(surface, lw::Color{5000, 0, 0, 0, 0});

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    const lw::Color foreground{5000, 0, 0, 0, 0};
    const lw::Color background{lw::Color::MaxComponent, lw::Color::MaxComponent, lw::Color::MaxComponent, 0, 0};
    const lw::Color expected0 =
        blendColor(foreground, background,
                   computeSpaceOverlayLevel(0U, 2U, makeTimingContext(0U, 0U), 0U,
                                            lumalink::render::waveform_engine::Waveform::Triangle, 0.5f));
    const lw::Color expected1 =
        blendColor(foreground, background,
                   computeSpaceOverlayLevel(1U, 2U, makeTimingContext(0U, 0U), 0U,
                                            lumalink::render::waveform_engine::Waveform::Triangle, 0.5f));
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected0);
    TEST_ASSERT_TRUE(surface.pixels()[1] == expected1);
}

void test_space_overlay_interpolates_against_fill_background()
{
    lumalink::render::IntensityInSpaceOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::DriftRateParameterId, makeIntValue(0)},
        {lumalink::render::effects_helper::MinimumLevelParameterId, makeFloatValue(0.5f)},
        {lumalink::render::effects_helper::MaximumLevelParameterId, makeFloatValue(0.5f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeFill.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette =
        lumalink::RuntimePalette::parse(lumalink::makeFullRangeStopPaletteSource("000000", "00FF00").c_str());
    PixelSurface surface(1);
    fillSurface(surface, lw::Color{4000, 0, 0, 0, 0});

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    const lw::Color background = lw::colors::palettes::samplePaletteAt<lw::Color>(palette.stops(), 0U, {});
    const lw::Color expected = blendColor(lw::Color{4000, 0, 0, 0, 0}, background,
                                          lumalink::render::effects_helper::sanitizeUnitIntervalU16(0.5f));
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
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
