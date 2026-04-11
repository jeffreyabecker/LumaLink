#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "TestPaletteFactories.h"
#include "modules/effects_core/firmware/effects/ComplementOverlay.h"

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

lumalink::render::EffectParameterValue makeFloatValue(const float value)
{
    return lumalink::render::EffectParameterValue{value};
}

lumalink::render::EffectParameterValue makeBoolValue(const bool value)
{
    return lumalink::render::EffectParameterValue{value};
}

void fillSurface(PixelSurface& surface, const lw::Color& color)
{
    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        surface.view()[index] = color;
    }
}

lw::Color complementColor(const lw::Color& color, const bool rgbOnly = true)
{
    lw::Color result{};
    result['R'] = static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['R']);
    result['G'] = static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['G']);
    result['B'] = static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['B']);
    result['C'] = rgbOnly ? color['C'] : static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['C']);
    result['W'] = rgbOnly ? color['W'] : static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['W']);
    return result;
}

lw::Color blendTowardComplement(const lw::Color& color, const float blendAmount, const bool rgbOnly = true)
{
    const uint16_t blend = lumalink::render::effects_helper::sanitizeUnitIntervalU16(blendAmount);
    const lw::Color complement = complementColor(color, rgbOnly);
    lw::Color result{};
    result['R'] = lumalink::render::effects_helper::interpolateUnitU16(color['R'], complement['R'], blend);
    result['G'] = lumalink::render::effects_helper::interpolateUnitU16(color['G'], complement['G'], blend);
    result['B'] = lumalink::render::effects_helper::interpolateUnitU16(color['B'], complement['B'], blend);
    result['C'] = lumalink::render::effects_helper::interpolateUnitU16(color['C'], complement['C'], blend);
    result['W'] = lumalink::render::effects_helper::interpolateUnitU16(color['W'], complement['W'], blend);
    return result;
}

} // namespace

void test_complement_overlay_with_zero_blend_preserves_foreground()
{
    lumalink::render::ComplementOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::BlendAmountParameterId, makeFloatValue(0.0f)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    auto palette = lumalink::test::makeStopPalette(lumalink::test::makeFullRangeStopPaletteSource("000000", "000000"));
    PixelSurface surface(2);
    fillSurface(surface, lw::Color{5000, 1500, 250, 0, 3000});

    (void)effect.render(surface.view(), *palette, lumalink::render::EffectRenderingContext{.renderSequence = 0});

    const lw::Color expected{5000, 1500, 250, 0, 3000};
    for (const lw::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == expected);
    }
}

void test_complement_overlay_with_full_blend_defaults_to_rgb_only()
{
    lumalink::render::ComplementOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::BlendAmountParameterId, makeFloatValue(1.0f)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    auto palette = lumalink::test::makeStopPalette(lumalink::test::makeFullRangeStopPaletteSource("000000", "000000"));
    PixelSurface surface(2);
    fillSurface(surface, lw::Color{1000, 2000, 3000, 4000, 5000});

    (void)effect.render(surface.view(), *palette, lumalink::render::EffectRenderingContext{.renderSequence = 10});

    const lw::Color expected = complementColor(lw::Color{1000, 2000, 3000, 4000, 5000});
    for (const lw::Color& pixel : surface.pixels())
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
    lumalink::render::ComplementOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::BlendAmountParameterId, makeFloatValue(1.0f)},
        {lumalink::render::effects_helper::RgbOnlyParameterId, makeBoolValue(false)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    auto palette = lumalink::test::makeStopPalette(lumalink::test::makeFullRangeStopPaletteSource("000000", "000000"));
    PixelSurface surface(1);
    fillSurface(surface, lw::Color{1000, 2000, 3000, 4000, 5000});

    (void)effect.render(surface.view(), *palette, lumalink::render::EffectRenderingContext{.renderSequence = 10});

    const lw::Color expected = complementColor(lw::Color{1000, 2000, 3000, 4000, 5000}, false);
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
}

void test_complement_overlay_with_partial_blend_interpolates_toward_complement()
{
    lumalink::render::ComplementOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::BlendAmountParameterId, makeFloatValue(0.25f)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    auto palette = lumalink::test::makeStopPalette(lumalink::test::makeFullRangeStopPaletteSource("000000", "000000"));
    PixelSurface surface(1);
    fillSurface(surface, lw::Color{8000, 12000, 16000, 20000, 24000});

    (void)effect.render(surface.view(), *palette, lumalink::render::EffectRenderingContext{.renderSequence = 123});

    const lw::Color expected = blendTowardComplement(lw::Color{8000, 12000, 16000, 20000, 24000}, 0.25f);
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
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}