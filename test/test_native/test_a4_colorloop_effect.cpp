#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "ColorTypes.h"
#include "render/EffectParameters.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/ColorLoopEffect.h"
#include "render/PaletteDefinitions.h"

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

LumaLink::Render::EffectParameterValue makeBoolValue(const bool value)
{
    return LumaLink::Render::EffectParameterValue{value};
}

} // namespace

void test_colorloop_effect_applies_phase_offset_fraction_to_palette_scroll()
{
    LumaLink::Render::ColorLoopEffect effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::ScrollRateParameterId, makeIntValue(0)},
        {LumaLink::Render::EffectsHelper::PhaseOffsetFractionParameterId, makeFloatValue(0.5f)},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::RuntimePalette::parse(
        (std::string("0,000000|127,00FF00|") +
         std::to_string(static_cast<unsigned long long>(LumaLink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(3);

    (void)effect.render(surface.view(), palette, LumaLink::Render::EffectRenderingContext{.renderSequence = 0});

    lw::colors::palettes::PaletteSampleOptions<lw::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    const lw::Color expected = lw::colors::palettes::samplePaletteAt<lw::Color>(
        palette.stops(),
        LumaLink::Render::EffectsHelper::computeTickPalettePhaseIndex(
            LumaLink::Render::EffectRenderingContext{.renderSequence = 0},
            LumaLink::Render::EffectsHelper::rendering_rate_t::zero(), 0.5f),
        options);
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
}

void test_colorloop_effect_scale_palette_applies_render_length_to_sampling_domain()
{
    LumaLink::Render::ColorLoopEffect effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::ScrollRateParameterId, makeIntValue(0)},
        {LumaLink::Render::EffectsHelper::PhaseOffsetFractionParameterId, makeFloatValue(1.0f)},
        {LumaLink::Render::EffectsHelper::ScalePaletteParameterId, makeBoolValue(true)},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::RuntimePalette::parse(
        (std::string("0,000000|127,00FF00|") +
         std::to_string(static_cast<unsigned long long>(LumaLink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, LumaLink::Render::EffectRenderingContext{.renderSequence = 0});

    lw::colors::palettes::PaletteSampleOptions<lw::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    options.scaledSampleCount = surface.pixels().size();

    const size_t phaseIndex = LumaLink::Render::EffectsHelper::computeTickPalettePhaseIndex(
        LumaLink::Render::EffectRenderingContext{.renderSequence = 0},
        LumaLink::Render::EffectsHelper::rendering_rate_t::zero(), 1.0f);

    const lw::Color expected = lw::colors::palettes::samplePaletteAt<lw::Color>(palette.stops(), phaseIndex, options);

    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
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
    return LumaLink::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
