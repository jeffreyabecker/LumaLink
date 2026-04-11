#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "render/EffectParameters.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/ColorLoopEffect.h"
#include "kernel/PaletteCatalogStore.h"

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

lumalink::render::EffectParameterValue makeBoolValue(const bool value)
{
    return lumalink::render::EffectParameterValue{value};
}

} // namespace

void test_colorloop_effect_applies_phase_offset_fraction_to_palette_scroll()
{
    lumalink::render::ColorLoopEffect effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ScrollRateParameterId, makeIntValue(0)},
        {lumalink::render::effects_helper::PhaseOffsetFractionParameterId, makeFloatValue(0.5f)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
        (std::string("0,000000|127,00FF00|") +
         std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(3);

    (void)effect.render(surface.view(), palette, lumalink::render::EffectRenderingContext{.renderSequence = 0});

    lw::colors::palettes::PaletteSampleOptions<lw::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    const lw::Color expected = lw::colors::palettes::samplePaletteAt<lw::Color>(
        palette.stops(),
        lumalink::render::effects_helper::computeTickPalettePhaseIndex(
            lumalink::render::EffectRenderingContext{.renderSequence = 0},
            lumalink::render::effects_helper::rendering_rate_t::zero(), 0.5f),
        options);
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
}

void test_colorloop_effect_scale_palette_applies_render_length_to_sampling_domain()
{
    lumalink::render::ColorLoopEffect effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ScrollRateParameterId, makeIntValue(0)},
        {lumalink::render::effects_helper::PhaseOffsetFractionParameterId, makeFloatValue(1.0f)},
        {lumalink::render::effects_helper::ScalePaletteParameterId, makeBoolValue(true)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
        (std::string("0,000000|127,00FF00|") +
         std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, lumalink::render::EffectRenderingContext{.renderSequence = 0});

    lw::colors::palettes::PaletteSampleOptions<lw::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    options.scaledSampleCount = surface.pixels().size();

    const size_t phaseIndex = lumalink::render::effects_helper::computeTickPalettePhaseIndex(
        lumalink::render::EffectRenderingContext{.renderSequence = 0},
        lumalink::render::effects_helper::rendering_rate_t::zero(), 1.0f);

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
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
