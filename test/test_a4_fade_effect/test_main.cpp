#include <unity.h>

#include <span>
#include <vector>

#include "ColorTypes.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/FadeEffect.h"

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

void assertPixelsEqual(const std::vector<PicoLED::Color>& actual, const std::vector<PicoLED::Color>& expected)
{
    TEST_ASSERT_EQUAL_UINT32(expected.size(), actual.size());
    for (size_t index = 0; index < expected.size(); ++index)
    {
        TEST_ASSERT_TRUE(actual[index] == expected[index]);
    }
}

PicoLED::Color darkestColor(const PicoLED::RuntimePalette& palette)
{
    const auto stops = palette.stops();
    PicoLED::Color darkest = stops.front().color;
    for (const auto& stop : stops)
    {
        if (stop.color < darkest)
        {
            darkest = stop.color;
        }
    }

    return darkest;
}

PicoLED::Color complimentaryColor(const PicoLED::Color& color)
{
    return PicoLED::Color{static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['R']),
                          static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['G']),
                          static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['B']),
                          static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['C']),
                          static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['W'])};
}

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_fade_effect_with_zero_cycle_time_holds_full_palette_accent_foreground()
{
    PicoLED::Render::FadeEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(0)},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,00FF00|255,FFFFFF");
    PixelSurface surface(5);

    const uint32_t delayMs = effect.render(surface.view(), palette, 0);
    TEST_ASSERT_EQUAL_UINT32(16, delayMs);

    const PicoLED::Color accent =
        lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), static_cast<size_t>(128), {});
    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == accent);
    }
}

void test_fade_effect_can_fade_to_black_background_at_half_cycle()
{
    PicoLED::Render::FadeEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::color1(PicoLED::Color{65535, 32768, 0, 0, 0});
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, 500);

    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == PicoLED::Color{});
    }
}

void test_fade_effect_blend_amount_scales_foreground_strength()
{
    PicoLED::Render::FadeEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,204080|255,FFFFFF");
    PixelSurface surface(3);

    (void)effect.render(surface.view(), palette, 0);

    const PicoLED::Color accent =
        lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), static_cast<size_t>(128), {});
    const PicoLED::Color expectedColor = lw::linearBlend(PicoLED::Color{}, accent, 0.5f);
    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == expectedColor);
    }
}

void test_fade_effect_with_fill_background_returns_background_at_low_point()
{
    PicoLED::Render::FadeEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeFill.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,FF0000|255,FFFFFF");
    PixelSurface surface(5);

    (void)effect.render(surface.view(), palette, 500);

    std::vector<PicoLED::Color> expected(5);
    const size_t written = lw::colors::palettes::samplePalette(palette, static_cast<size_t>(0), expected);
    TEST_ASSERT_EQUAL_UINT32(5, static_cast<uint32_t>(written));
    assertPixelsEqual(surface.pixels(), expected);
}

void test_fade_effect_with_darkest_complimentary_background_returns_reducer_at_low_point()
{
    PicoLED::Render::FadeEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeDarkestComplimentary.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,300000|127,000005|255,200200");
    PixelSurface surface(5);

    (void)effect.render(surface.view(), palette, 500);

    const PicoLED::Color expected = complimentaryColor(darkestColor(palette));
    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == expected);
    }
}

void test_fade_effect_with_white_background_returns_white_at_low_point()
{
    PicoLED::Render::FadeEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeWhite.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,FF0000|255,FFFFFF");
    PixelSurface surface(5);

    (void)effect.render(surface.view(), palette, 500);

    const PicoLED::Color white{65535, 65535, 65535, 0, 0};
    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == white);
    }
}

void test_fade_effect_triangle_waveform_reaches_background_at_half_cycle()
{
    PicoLED::Render::FadeEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformTriangle.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,FF0000|255,FFFFFF");
    PixelSurface surface(3);

    (void)effect.render(surface.view(), palette, 500);

    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == PicoLED::Color{});
    }
}

void test_fade_effect_saw_waveform_ramps_down_between_cycle_start_and_half_cycle()
{
    PicoLED::Render::FadeEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformSaw.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,808080|255,FFFFFF");
    PixelSurface surface(1);

    (void)effect.render(surface.view(), palette, 250);

    const PicoLED::Color accent =
        lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), static_cast<size_t>(128), {});
    TEST_ASSERT_FALSE(surface.pixels()[0] == accent);
    TEST_ASSERT_FALSE(surface.pixels()[0] == PicoLED::Color{});
}

void test_fade_effect_pulse_waveform_holds_foreground_then_drops_to_background()
{
    PicoLED::Render::FadeEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformPulse.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,00FF00|255,FFFFFF");
    PixelSurface earlySurface(1);
    PixelSurface lateSurface(1);

    (void)effect.render(earlySurface.view(), palette, 0);
    (void)effect.render(lateSurface.view(), palette, 500);

    const PicoLED::Color accent =
        lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), static_cast<size_t>(128), {});
    TEST_ASSERT_TRUE(earlySurface.pixels()[0] == accent);
    TEST_ASSERT_TRUE(lateSurface.pixels()[0] == PicoLED::Color{});
}

void test_fade_effect_eased_breathe_waveform_differs_from_linear_triangle_mid_cycle()
{
    PicoLED::Render::FadeEffect triangleEffect(16);
    PicoLED::Render::FadeEffect breatheEffect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> triangleParameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformTriangle.data())},
    };
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> breatheParameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
        {PicoLED::Render::EffectsHelper::WaveformParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WaveformEasedBreathe.data())},
    };
    triangleEffect.setParameters(triangleParameters);
    breatheEffect.setParameters(breatheParameters);

    PicoLED::RuntimePalette trianglePalette = PicoLED::RuntimePalette::parse("0,000000|127,808080|255,FFFFFF");
    PicoLED::RuntimePalette breathePalette = PicoLED::RuntimePalette::parse("0,000000|127,808080|255,FFFFFF");
    PixelSurface triangleSurface(1);
    PixelSurface breatheSurface(1);

    (void)triangleEffect.render(triangleSurface.view(), trianglePalette, 125);
    (void)breatheEffect.render(breatheSurface.view(), breathePalette, 125);

    TEST_ASSERT_FALSE(triangleSurface.pixels()[0] == breatheSurface.pixels()[0]);
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_fade_effect_with_zero_cycle_time_holds_full_palette_accent_foreground);
    RUN_TEST(test_fade_effect_can_fade_to_black_background_at_half_cycle);
    RUN_TEST(test_fade_effect_blend_amount_scales_foreground_strength);
    RUN_TEST(test_fade_effect_with_fill_background_returns_background_at_low_point);
    RUN_TEST(test_fade_effect_with_darkest_complimentary_background_returns_reducer_at_low_point);
    RUN_TEST(test_fade_effect_with_white_background_returns_white_at_low_point);
    RUN_TEST(test_fade_effect_triangle_waveform_reaches_background_at_half_cycle);
    RUN_TEST(test_fade_effect_saw_waveform_ramps_down_between_cycle_start_and_half_cycle);
    RUN_TEST(test_fade_effect_pulse_waveform_holds_foreground_then_drops_to_background);
    RUN_TEST(test_fade_effect_eased_breathe_waveform_differs_from_linear_triangle_mid_cycle);
    return UNITY_END();
}