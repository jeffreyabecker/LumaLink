#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "ColorTypes.h"
#include "TestPaletteFactories.h"
#include "modules/effects_core/firmware/ComplementOverlay.h"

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

PicoLED::Render::EffectParameterValue makeFloatValue(const float value)
{
    return PicoLED::Render::EffectParameterValue{value};
}

PicoLED::Render::EffectParameterValue makeBoolValue(const bool value)
{
    return PicoLED::Render::EffectParameterValue{value};
}

void fillSurface(PixelSurface& surface, const PicoLED::Color& color)
{
    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        surface.view()[index] = color;
    }
}

PicoLED::Color complementColor(const PicoLED::Color& color, const bool rgbOnly = true)
{
    PicoLED::Color result{};
    result['R'] = static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['R']);
    result['G'] = static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['G']);
    result['B'] = static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['B']);
    result['C'] =
        rgbOnly ? color['C'] : static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['C']);
    result['W'] =
        rgbOnly ? color['W'] : static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['W']);
    return result;
}

PicoLED::Color blendTowardComplement(const PicoLED::Color& color, const float blendAmount, const bool rgbOnly = true)
{
    const uint16_t blend = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(blendAmount);
    const PicoLED::Color complement = complementColor(color, rgbOnly);
    PicoLED::Color result{};
    result['R'] = PicoLED::Render::EffectsHelper::interpolateUnitU16(color['R'], complement['R'], blend);
    result['G'] = PicoLED::Render::EffectsHelper::interpolateUnitU16(color['G'], complement['G'], blend);
    result['B'] = PicoLED::Render::EffectsHelper::interpolateUnitU16(color['B'], complement['B'], blend);
    result['C'] = PicoLED::Render::EffectsHelper::interpolateUnitU16(color['C'], complement['C'], blend);
    result['W'] = PicoLED::Render::EffectsHelper::interpolateUnitU16(color['W'], complement['W'], blend);
    return result;
}

} // namespace

void test_complement_overlay_with_zero_blend_preserves_foreground()
{
    PicoLED::Render::ComplementOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(0.0f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    auto palette = PicoLED::Test::makeStopPalette(PicoLED::Test::makeFullRangeStopPaletteSource("000000", "000000"));
    PixelSurface surface(2);
    fillSurface(surface, PicoLED::Color{5000, 1500, 250, 0, 3000});

    (void)effect.render(surface.view(), *palette, PicoLED::Render::EffectRenderingContext{.renderSequence = 0});

    const PicoLED::Color expected{5000, 1500, 250, 0, 3000};
    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == expected);
    }
}

void test_complement_overlay_with_full_blend_defaults_to_rgb_only()
{
    PicoLED::Render::ComplementOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(1.0f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    auto palette = PicoLED::Test::makeStopPalette(PicoLED::Test::makeFullRangeStopPaletteSource("000000", "000000"));
    PixelSurface surface(2);
    fillSurface(surface, PicoLED::Color{1000, 2000, 3000, 4000, 5000});

    (void)effect.render(surface.view(), *palette, PicoLED::Render::EffectRenderingContext{.renderSequence = 10});

    const PicoLED::Color expected = complementColor(PicoLED::Color{1000, 2000, 3000, 4000, 5000});
    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_EQUAL_UINT16(expected['R'], pixel['R']);
        TEST_ASSERT_EQUAL_UINT16(expected['G'], pixel['G']);
        TEST_ASSERT_EQUAL_UINT16(expected['B'], pixel['B']);
        TEST_ASSERT_EQUAL_UINT16(expected['C'], pixel['C']);
        TEST_ASSERT_EQUAL_UINT16(expected['W'], pixel['W']);
    }
}

void test_complement_overlay_can_complement_all_channels_when_rgb_only_is_false()
{
    PicoLED::Render::ComplementOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::RgbOnlyParameterId, makeBoolValue(false)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    auto palette = PicoLED::Test::makeStopPalette(PicoLED::Test::makeFullRangeStopPaletteSource("000000", "000000"));
    PixelSurface surface(1);
    fillSurface(surface, PicoLED::Color{1000, 2000, 3000, 4000, 5000});

    (void)effect.render(surface.view(), *palette, PicoLED::Render::EffectRenderingContext{.renderSequence = 10});

    const PicoLED::Color expected = complementColor(PicoLED::Color{1000, 2000, 3000, 4000, 5000}, false);
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
}

void test_complement_overlay_with_partial_blend_interpolates_toward_complement()
{
    PicoLED::Render::ComplementOverlay effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(0.25f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    auto palette = PicoLED::Test::makeStopPalette(PicoLED::Test::makeFullRangeStopPaletteSource("000000", "000000"));
    PixelSurface surface(1);
    fillSurface(surface, PicoLED::Color{8000, 12000, 16000, 20000, 24000});

    (void)effect.render(surface.view(), *palette, PicoLED::Render::EffectRenderingContext{.renderSequence = 123});

    const PicoLED::Color expected = blendTowardComplement(PicoLED::Color{8000, 12000, 16000, 20000, 24000}, 0.25f);
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_complement_overlay_with_zero_blend_preserves_foreground);
    RUN_TEST(test_complement_overlay_with_full_blend_defaults_to_rgb_only);
    RUN_TEST(test_complement_overlay_can_complement_all_channels_when_rgb_only_is_false);
    RUN_TEST(test_complement_overlay_with_partial_blend_interpolates_toward_complement);
    return UNITY_END();
}

int run_test_a4_complement_overlay()
{
    return PicoLED::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}