#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "render/EffectParameters.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/WipeTravelEffect.h"
#include "kernel/PaletteCatalogStore.h"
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

lumalink::render::EffectRenderingContext
makeTimingContext(const uint32_t positionUnits, const uint32_t renderSequence = 0U, const uint32_t tickQuantum = 1U)
{
    const uint32_t quantum = tickQuantum == 0U ? 1U : tickQuantum;
    return lumalink::render::EffectRenderingContext{
        .renderSequence = renderSequence,
        .tickIndex = positionUnits / quantum,
    };
}

} // namespace

void test_wipe_effect_reveals_foreground_over_black_by_travel_rate()
{
    lumalink::render::WipeTravelEffect effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {lumalink::render::effects_helper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeBlack.data())},
        {lumalink::render::effects_helper::TravelModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::TravelModeOneWayReset.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{65535, 65535, 65535, 0, 0});
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, makeTimingContext(500U, 500U));

    const lw::Color white{65535, 65535, 65535, 0, 0};
    TEST_ASSERT_TRUE(surface.pixels()[0] == white);
    TEST_ASSERT_TRUE(surface.pixels()[1] == white);
    TEST_ASSERT_TRUE(surface.pixels()[2] == lw::Color{});
    TEST_ASSERT_TRUE(surface.pixels()[3] == lw::Color{});
}

void test_wipe_effect_fill_background_uses_palette_field_after_seam()
{
    lumalink::render::WipeTravelEffect effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {lumalink::render::effects_helper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeFill.data())},
        {lumalink::render::effects_helper::TravelModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::TravelModeOneWayReset.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
        (std::string("0,000000|127,00FF00|") +
         std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, makeTimingContext(250U, 250U));

    std::vector<lw::Color> expectedBackground(4);
    lw::colors::palettes::PaletteSampleOptions<lw::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(lw::colors::palettes::samplePalette(
                                    palette, static_cast<size_t>(0), expectedBackground, options)));

    TEST_ASSERT_TRUE(surface.pixels()[2] == expectedBackground[2]);
    TEST_ASSERT_TRUE(surface.pixels()[3] == expectedBackground[3]);
}

void test_wipe_effect_matches_equal_tick_position_across_different_tick_quanta()
{
    lumalink::render::WipeTravelEffect fineTickEffect{};
    lumalink::render::WipeTravelEffect coarseTickEffect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {lumalink::render::effects_helper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeBlack.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    fineTickEffect.setParameters(parameters, parameterContext);
    coarseTickEffect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{65535, 65535, 65535, 0, 0});
    PixelSurface fastSurface(4);
    PixelSurface coarseSurface(4);

    (void)fineTickEffect.render(fastSurface.view(), palette, makeTimingContext(500U, 500U, 1U));
    (void)coarseTickEffect.render(coarseSurface.view(), palette, makeTimingContext(2500U, 100U, 5U));

    for (std::size_t index = 0; index < fastSurface.pixels().size(); ++index)
    {
        TEST_ASSERT_TRUE(fastSurface.pixels()[index] == coarseSurface.pixels()[index]);
    }
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_wipe_effect_reveals_foreground_over_black_by_travel_rate);
    RUN_TEST(test_wipe_effect_fill_background_uses_palette_field_after_seam);
    RUN_TEST(test_wipe_effect_matches_equal_tick_position_across_different_tick_quanta);
    return UNITY_END();
}

int run_test_a4_wipe_effect()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}