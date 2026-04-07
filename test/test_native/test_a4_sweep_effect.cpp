#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "ColorTypes.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/WipeTravelEffect.h"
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

LumaLink::Render::EffectRenderingContext
makeTimingContext(const uint32_t positionUnits, const uint32_t renderSequence = 0U, const uint32_t tickQuantum = 1U)
{
    const uint32_t quantum = tickQuantum == 0U ? 1U : tickQuantum;
    return LumaLink::Render::EffectRenderingContext{
        .renderSequence = renderSequence,
        .tickIndex = positionUnits / quantum,
    };
}

} // namespace

void test_sweep_effect_reaches_full_foreground_at_travel_rate_peak()
{
    LumaLink::Render::WipeTravelEffect effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1024.0f))},
        {LumaLink::Render::EffectsHelper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {LumaLink::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::BackgroundModeBlack.data())},
        {LumaLink::Render::EffectsHelper::TravelModeParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::TravelModeBounceRefill.data())},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::Test::makeSolidPalette(lw::Color{65535, 0, 0, 0, 0});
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
    LumaLink::Render::WipeTravelEffect effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1024.0f))},
        {LumaLink::Render::EffectsHelper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {LumaLink::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::BackgroundModeBlack.data())},
        {LumaLink::Render::EffectsHelper::TravelModeParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::TravelModeBounceRefill.data())},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::Test::makeSolidPalette(lw::Color{65535, 0, 0, 0, 0});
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
    LumaLink::Render::WipeTravelEffect fastEffect{};
    LumaLink::Render::WipeTravelEffect slowEffect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> fastParameters = {
        {LumaLink::Render::EffectsHelper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {LumaLink::Render::EffectsHelper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {LumaLink::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::BackgroundModeBlack.data())},
    };
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> slowParameters = {
        {LumaLink::Render::EffectsHelper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(2000.0f))},
        {LumaLink::Render::EffectsHelper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {LumaLink::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::BackgroundModeBlack.data())},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    fastEffect.setParameters(fastParameters, parameterContext);
    slowEffect.setParameters(slowParameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::Test::makeSolidPalette(lw::Color{65535, 0, 0, 0, 0});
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
    return LumaLink::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}