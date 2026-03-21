#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "ColorTypes.h"
#include "render/EffectParameters.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/ColorLoopEffect.h"
#include "render/PaletteDefinitions.h"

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

PicoLED::Render::EffectParameterValue makeBoolValue(const bool value)
{
    return PicoLED::Render::EffectParameterValue{value};
}

} // namespace

void test_colorloop_effect_applies_phase_offset_fraction_to_palette_scroll()
{
    PicoLED::Render::ColorLoopEffect effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::ScrollRateParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::PhaseOffsetFractionParameterId, makeFloatValue(0.5f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse(
        (std::string("0,000000|127,00FF00|") +
         std::to_string(static_cast<unsigned long long>(PicoLED::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(3);

    (void)effect.render(surface.view(), palette, PicoLED::Render::EffectRenderingContext{.renderSequence = 0});

    lw::colors::palettes::PaletteSampleOptions<PicoLED::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    const PicoLED::Color expected = lw::colors::palettes::samplePaletteAt<PicoLED::Color>(
        palette.stops(),
        PicoLED::Render::EffectsHelper::computeTickPalettePhaseIndex(
            PicoLED::Render::EffectRenderingContext{.renderSequence = 0},
            PicoLED::Render::EffectsHelper::rendering_rate_t::zero(), 0.5f),
        options);
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
}

void test_colorloop_effect_scale_palette_applies_render_length_to_sampling_domain()
{
    PicoLED::Render::ColorLoopEffect effect{};
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::ScrollRateParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::PhaseOffsetFractionParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::ScalePaletteParameterId, makeBoolValue(true)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse(
        (std::string("0,000000|127,00FF00|") +
         std::to_string(static_cast<unsigned long long>(PicoLED::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, PicoLED::Render::EffectRenderingContext{.renderSequence = 0});

    lw::colors::palettes::PaletteSampleOptions<PicoLED::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    options.scaledSampleCount = surface.pixels().size();

    const size_t phaseIndex = PicoLED::Render::EffectsHelper::computeTickPalettePhaseIndex(
        PicoLED::Render::EffectRenderingContext{.renderSequence = 0},
        PicoLED::Render::EffectsHelper::rendering_rate_t::zero(), 1.0f);
    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        const PicoLED::Color expected =
            lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), phaseIndex + index, options);
        TEST_ASSERT_TRUE(surface.pixels()[index] == expected);
    }
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_colorloop_effect_applies_phase_offset_fraction_to_palette_scroll);
    RUN_TEST(test_colorloop_effect_scale_palette_applies_render_length_to_sampling_domain);
    return UNITY_END();
}

int run_test_a4_colorloop_effect()
{
    return PicoLED::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
