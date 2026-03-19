#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "ColorTypes.h"
#include "render/EffectTimingContext.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/WipeTravelEffect.h"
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

} // namespace

void test_wipe_effect_reveals_foreground_over_black_by_travel_time()
{
    PicoLED::Render::WipeTravelEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::TravelRateParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
        {PicoLED::Render::EffectsHelper::TravelModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::TravelModeOneWayReset.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{65535, 65535, 65535, 0, 0});
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, PicoLED::Render::EffectTimingContext{.renderSequence = 500});

    const PicoLED::Color white{65535, 65535, 65535, 0, 0};
    TEST_ASSERT_TRUE(surface.pixels()[0] == white);
    TEST_ASSERT_TRUE(surface.pixels()[1] == white);
    TEST_ASSERT_TRUE(surface.pixels()[2] == PicoLED::Color{});
    TEST_ASSERT_TRUE(surface.pixels()[3] == PicoLED::Color{});
}

void test_wipe_effect_fill_background_uses_palette_field_after_seam()
{
    PicoLED::Render::WipeTravelEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::TravelRateParameterId, makeIntValue(1000)},
        {PicoLED::Render::EffectsHelper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeFill.data())},
        {PicoLED::Render::EffectsHelper::TravelModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::TravelModeOneWayReset.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse(
        (std::string("0,000000|127,00FF00|") +
         std::to_string(static_cast<unsigned long long>(PicoLED::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, PicoLED::Render::EffectTimingContext{.renderSequence = 250});

    std::vector<PicoLED::Color> expectedBackground(4);
    lw::colors::palettes::PaletteSampleOptions<PicoLED::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(lw::colors::palettes::samplePalette(
                                    palette, static_cast<size_t>(0), expectedBackground, options)));

    TEST_ASSERT_TRUE(surface.pixels()[2] == expectedBackground[2]);
    TEST_ASSERT_TRUE(surface.pixels()[3] == expectedBackground[3]);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_wipe_effect_reveals_foreground_over_black_by_travel_time);
    RUN_TEST(test_wipe_effect_fill_background_uses_palette_field_after_seam);
    return UNITY_END();
}

int run_test_a4_wipe_effect()
{
    return PicoLED::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}