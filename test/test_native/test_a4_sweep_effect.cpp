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

float durationSecondsFromLegacyRate(const float legacyRate, const uint32_t millisecondsPerTick = 33U)
{
    if (!(legacyRate > 0.0f))
    {
        return 0.0f;
    }

    return 65536.0f / (legacyRate * (1000.0f / static_cast<float>(millisecondsPerTick)));
}

PicoLED::Render::EffectRenderingContext
makeTimingContext(const uint32_t positionUnits, const uint32_t renderSequence = 0U, const uint32_t tickQuantum = 1U)
{
    const uint32_t quantum = tickQuantum == 0U ? 1U : tickQuantum;
    return PicoLED::Render::EffectRenderingContext{
        .renderSequence = renderSequence,
        .tickIndex = positionUnits / quantum,
    };
}

} // namespace

void test_sweep_effect_reaches_full_foreground_at_travel_rate_peak()
{
    PicoLED::Render::WipeTravelEffect effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1024.0f))},
        {PicoLED::Render::EffectsHelper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
        {PicoLED::Render::EffectsHelper::TravelModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::TravelModeBounceRefill.data())},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{65535, 0, 0, 0, 0});
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, makeTimingContext(32U, 32U));

    const PicoLED::Color red{65535, 0, 0, 0, 0};
    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == red);
    }
}

void test_sweep_effect_refills_back_toward_background_on_return_leg()
{
    PicoLED::Render::WipeTravelEffect effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1024.0f))},
        {PicoLED::Render::EffectsHelper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
        {PicoLED::Render::EffectsHelper::TravelModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::TravelModeBounceRefill.data())},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{65535, 0, 0, 0, 0});
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, makeTimingContext(48U, 48U));

    const PicoLED::Color red{65535, 0, 0, 0, 0};
    TEST_ASSERT_TRUE(surface.pixels()[0] == red);
    TEST_ASSERT_TRUE(surface.pixels()[1] == red);
    TEST_ASSERT_TRUE(surface.pixels()[2] == PicoLED::Color{});
    TEST_ASSERT_TRUE(surface.pixels()[3] == PicoLED::Color{});
}

void test_sweep_effect_equal_relative_travel_progress_matches_across_scaled_travel_spans()
{
    PicoLED::Render::WipeTravelEffect fastEffect{};
    PicoLED::Render::WipeTravelEffect slowEffect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> fastParameters = {
        {PicoLED::Render::EffectsHelper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(1000.0f))},
        {PicoLED::Render::EffectsHelper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
    };
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> slowParameters = {
        {PicoLED::Render::EffectsHelper::TravelRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(2000.0f))},
        {PicoLED::Render::EffectsHelper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    fastEffect.setParameters(fastParameters, parameterContext);
    slowEffect.setParameters(slowParameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{65535, 0, 0, 0, 0});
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
    return PicoLED::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}