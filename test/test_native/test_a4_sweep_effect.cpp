#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/WipeTravelEffect.h"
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

void test_sweep_effect_reaches_full_foreground_at_travel_rate_peak()
{
    lumalink::render::WipeTravelEffect effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1024.0f))},
        {lumalink::render::effects_helper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeBlack.data())},
        {lumalink::render::effects_helper::TravelModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::TravelModeBounceRefill.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{65535, 0, 0, 0, 0});
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, makeTimingContext(32U, 32U));

    const lw::Color red{65535, 0, 0, 0, 0};
    for (const lw::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == red);
    }
}

void test_sweep_effect_refills_back_toward_background_on_return_leg()
{
    lumalink::render::WipeTravelEffect effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1024.0f))},
        {lumalink::render::effects_helper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeBlack.data())},
        {lumalink::render::effects_helper::TravelModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::TravelModeBounceRefill.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{65535, 0, 0, 0, 0});
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, makeTimingContext(48U, 48U));

    const lw::Color red{65535, 0, 0, 0, 0};
    TEST_ASSERT_TRUE(surface.pixels()[0] == red);
    TEST_ASSERT_TRUE(surface.pixels()[1] == red);
    TEST_ASSERT_TRUE(surface.pixels()[2] == lw::Color{});
    TEST_ASSERT_TRUE(surface.pixels()[3] == lw::Color{});
}

void test_sweep_effect_equal_relative_travel_progress_matches_across_scaled_travel_spans()
{
    lumalink::render::WipeTravelEffect fastEffect{};
    lumalink::render::WipeTravelEffect slowEffect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> fastParameters = {
        {lumalink::render::effects_helper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {lumalink::render::effects_helper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeBlack.data())},
    };
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> slowParameters = {
        {lumalink::render::effects_helper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(2000.0f))},
        {lumalink::render::effects_helper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeBlack.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    fastEffect.setParameters(fastParameters, parameterContext);
    slowEffect.setParameters(slowParameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{65535, 0, 0, 0, 0});
    PixelSurface fastSurface(4);
    PixelSurface slowSurface(4);

    (void)fastEffect.render(fastSurface.view(), palette, makeTimingContext(500U, 500U));
    (void)slowEffect.render(slowSurface.view(), palette, makeTimingContext(1000U, 1000U));

    for (std::size_t index = 0; index < fastSurface.pixels().size(); ++index)
    {
        TEST_ASSERT_TRUE(fastSurface.pixels()[index] == slowSurface.pixels()[index]);
    }
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_sweep_effect_reaches_full_foreground_at_travel_rate_peak);
    RUN_TEST(test_sweep_effect_refills_back_toward_background_on_return_leg);
    RUN_TEST(test_sweep_effect_equal_relative_travel_progress_matches_across_scaled_travel_spans);
    return UNITY_END();
}

int run_test_a4_sweep_effect()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}