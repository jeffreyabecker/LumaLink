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

PicoLED::Color averageColor(const PicoLED::RuntimePalette& palette)
{
    const auto stops = palette.stops();
    uint64_t red = 0;
    uint64_t green = 0;
    uint64_t blue = 0;
    uint64_t coolWhite = 0;
    uint64_t warmWhite = 0;

    for (const auto& stop : stops)
    {
        red += static_cast<uint64_t>(stop.color['R']);
        green += static_cast<uint64_t>(stop.color['G']);
        blue += static_cast<uint64_t>(stop.color['B']);
        coolWhite += static_cast<uint64_t>(stop.color['C']);
        warmWhite += static_cast<uint64_t>(stop.color['W']);
    }

    const uint64_t count = static_cast<uint64_t>(stops.size());
    return PicoLED::Color{static_cast<PicoLED::Color::ComponentType>(red / count),
                          static_cast<PicoLED::Color::ComponentType>(green / count),
                          static_cast<PicoLED::Color::ComponentType>(blue / count),
                          static_cast<PicoLED::Color::ComponentType>(coolWhite / count),
                          static_cast<PicoLED::Color::ComponentType>(warmWhite / count)};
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

    const PicoLED::Color accent =
        lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), static_cast<size_t>(128), {});
    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == accent);
    }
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

void test_blink_effect_fill_background_is_used_when_unlit()
{
    PicoLED::Render::BlinkEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::LitFractionParameterId, makeFloatValue(0.25f)},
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

void test_blink_effect_average_complimentary_background_is_used_when_unlit()
{
    PicoLED::Render::BlinkEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleTimeMsParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::LitFractionParameterId, makeFloatValue(0.25f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeAverageComplimentary.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,100000|127,002000|255,000004");
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, 500);

    const PicoLED::Color expected = complimentaryColor(averageColor(palette));
    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == expected);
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
    RUN_TEST(test_blink_effect_fill_background_is_used_when_unlit);
    RUN_TEST(test_blink_effect_average_complimentary_background_is_used_when_unlit);
    RUN_TEST(test_blink_effect_can_gate_to_white_background);
    return UNITY_END();
}