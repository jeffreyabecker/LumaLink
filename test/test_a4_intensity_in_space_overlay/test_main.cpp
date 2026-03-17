#include <unity.h>

#include <span>
#include <vector>

#include "ColorTypes.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/IntensityInSpaceOverlay.h"
#include "render/PaletteDefinitions.h"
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

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_space_overlay_with_constant_levels_applies_uniform_scaling()
{
    PicoLED::Render::IntensityInSpaceOverlay effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::PhaseTimeMsParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(0.5f)},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface surface(4);
    fillSurface(surface, PicoLED::Color{4000, 1000, 0, 0, 0});

    const uint32_t delayMs = effect.render(surface.view(), palette, 0);
    TEST_ASSERT_EQUAL_UINT32(16, delayMs);

    const PicoLED::Color expected =
        scaledColor(PicoLED::Color{4000, 1000, 0, 0, 0}, PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.5f));
    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == expected);
    }
}

void test_space_overlay_phase_offset_moves_triangle_low_point_across_segment()
{
    PicoLED::Render::IntensityInSpaceOverlay effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::PhaseTimeMsParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::PhaseOffsetFractionParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformTriangle.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface surface(2);
    fillSurface(surface, PicoLED::Color{5000, 0, 0, 0, 0});

    (void)effect.render(surface.view(), palette, 0);

    const PicoLED::Color expectedLow{5000, 0, 0, 0, 0};
    const PicoLED::Color expectedHigh{};
    TEST_ASSERT_TRUE(surface.pixels()[0] == expectedLow);
    TEST_ASSERT_TRUE(surface.pixels()[1] == expectedHigh);
}

void test_space_overlay_phase_time_animates_spatial_pattern()
{
    PicoLED::Render::IntensityInSpaceOverlay effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::PhaseTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformPulse.data())},
        {PicoLED::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(1.0f)},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface earlySurface(4);
    PixelSurface lateSurface(4);
    fillSurface(earlySurface, PicoLED::Color{3000, 0, 0, 0, 0});
    fillSurface(lateSurface, PicoLED::Color{3000, 0, 0, 0, 0});

    (void)effect.render(earlySurface.view(), palette, 0);
    (void)effect.render(lateSurface.view(), palette, 500);

    const PicoLED::Color expectedHigh{};
    const PicoLED::Color expectedLow{3000, 0, 0, 0, 0};
    TEST_ASSERT_TRUE(earlySurface.pixels()[1] == expectedHigh);
    TEST_ASSERT_TRUE(lateSurface.pixels()[1] == expectedLow);
}

void test_space_overlay_uses_background_mode_for_high_points()
{
    PicoLED::Render::IntensityInSpaceOverlay effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::PhaseTimeMsParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::PhaseOffsetFractionParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeWhite.data())},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformTriangle.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface surface(2);
    fillSurface(surface, PicoLED::Color{5000, 0, 0, 0, 0});

    (void)effect.render(surface.view(), palette, 0);

    const PicoLED::Color expectedForeground{5000, 0, 0, 0, 0};
    const PicoLED::Color expectedBackground{PicoLED::Color::MaxComponent, PicoLED::Color::MaxComponent,
                                            PicoLED::Color::MaxComponent, 0, 0};
    TEST_ASSERT_TRUE(surface.pixels()[0] == expectedForeground);
    TEST_ASSERT_TRUE(surface.pixels()[1] == expectedBackground);
}

void test_space_overlay_interpolates_against_fill_background()
{
    PicoLED::Render::IntensityInSpaceOverlay effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::PhaseTimeMsParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::MinimumLevelParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::MaximumLevelParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeFill.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette =
        PicoLED::RuntimePalette::parse(PicoLED::makeFullRangeStopPaletteSource("000000", "00FF00").c_str());
    PixelSurface surface(1);
    fillSurface(surface, PicoLED::Color{4000, 0, 0, 0, 0});

    (void)effect.render(surface.view(), palette, 0);

    const PicoLED::Color background = lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), 0U, {});
    const PicoLED::Color expected = blendColor(PicoLED::Color{4000, 0, 0, 0, 0}, background,
                                               PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.5f));
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_space_overlay_with_constant_levels_applies_uniform_scaling);
    RUN_TEST(test_space_overlay_phase_offset_moves_triangle_low_point_across_segment);
    RUN_TEST(test_space_overlay_phase_time_animates_spatial_pattern);
    RUN_TEST(test_space_overlay_uses_background_mode_for_high_points);
    RUN_TEST(test_space_overlay_interpolates_against_fill_background);
    return UNITY_END();
}