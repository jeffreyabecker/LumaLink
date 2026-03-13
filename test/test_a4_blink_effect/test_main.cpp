#include <unity.h>

#include <span>
#include <vector>

#include "ColorTypes.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/BlinkEffect.h"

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

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_blink_effect_with_zero_cycle_time_holds_palette_foreground()
{
    PicoLED::Render::BlinkEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(0)},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000033|255,00FFCC");
    PixelSurface surface(4);

    const uint32_t delayMs = effect.render(surface.view(), palette, 0);
    TEST_ASSERT_EQUAL_UINT32(16, delayMs);

    std::vector<PicoLED::Color> expected(4);
    const size_t written = lw::colors::palettes::samplePalette(palette, static_cast<size_t>(0), expected);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(written));
    assertPixelsEqual(surface.pixels(), expected);
}

void test_blink_effect_can_gate_to_black_background()
{
    PicoLED::Render::BlinkEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::LitFractionParameterId, makeFloatValue(0.25f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::color1(PicoLED::Color{65535, 65535, 65535, 0, 0});
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, 500);

    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == PicoLED::Color{});
    }
}

void test_blink_effect_palette_fill_background_is_used_when_unlit()
{
    PicoLED::Render::BlinkEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::LitFractionParameterId, makeFloatValue(0.25f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModePaletteFill.data())},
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

void test_blink_effect_palette_accent_uses_accent_color_foreground()
{
    PicoLED::Render::BlinkEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::ColorModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::ColorModePaletteAccent.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,00FF00|255,FFFFFF");
    PixelSurface surface(6);

    (void)effect.render(surface.view(), palette, 0);

    const PicoLED::Color accent =
        lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), static_cast<size_t>(128), {});
    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == accent);
    }
}

void test_blink_effect_can_gate_to_white_background()
{
    PicoLED::Render::BlinkEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::LitFractionParameterId, makeFloatValue(0.25f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeWhite.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::color1(PicoLED::Color{0, 0, 0, 0, 0});
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, 500);

    const PicoLED::Color white{65535, 65535, 65535, 0, 0};
    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == white);
    }
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_blink_effect_with_zero_cycle_time_holds_palette_foreground);
    RUN_TEST(test_blink_effect_can_gate_to_black_background);
    RUN_TEST(test_blink_effect_palette_fill_background_is_used_when_unlit);
    RUN_TEST(test_blink_effect_palette_accent_uses_accent_color_foreground);
    RUN_TEST(test_blink_effect_can_gate_to_white_background);
    return UNITY_END();
}