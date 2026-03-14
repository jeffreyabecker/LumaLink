#include <unity.h>

#include <span>
#include <vector>

#include "ColorTypes.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/ColorloopEffect.h"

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

void setUp()
{
}

void tearDown()
{
}

void test_colorloop_effect_applies_phase_offset_fraction_to_palette_scroll()
{
    PicoLED::Render::ColorloopEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::PhaseTimeMsParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::PhaseOffsetFractionParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(1.0f)},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,00FF00|255,FFFFFF");
    PixelSurface surface(3);

    (void)effect.render(surface.view(), palette, 0);

    lw::colors::palettes::PaletteSampleOptions<PicoLED::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    const PicoLED::Color expected = lw::colors::palettes::samplePaletteAt<PicoLED::Color>(
        palette.stops(), PicoLED::Render::EffectsHelper::computePalettePhaseIndex(0, 0, 0.5f), options);
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
}

void test_colorloop_effect_blend_amount_desaturates_toward_white()
{
    PicoLED::Render::ColorloopEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::PhaseTimeMsParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(0.0f)},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,204080|255,FFFFFF");
    PixelSurface surface(2);

    (void)effect.render(surface.view(), palette, 0);

    const PicoLED::Color white{65535, 65535, 65535, 65535, 65535};
    TEST_ASSERT_TRUE(surface.pixels()[0] == white);
    TEST_ASSERT_TRUE(surface.pixels()[1] == white);
}

void test_colorloop_effect_scale_palette_applies_render_length_to_sampling_domain()
{
    PicoLED::Render::ColorloopEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::PhaseTimeMsParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::PhaseOffsetFractionParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::BlendAmountParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::ScalePaletteParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::ScalePaletteOn.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,00FF00|255,FFFFFF");
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, 0);

    lw::colors::palettes::PaletteSampleOptions<PicoLED::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    options.scaledSampleCount = surface.pixels().size();

    const size_t phaseIndex = PicoLED::Render::EffectsHelper::computePalettePhaseIndex(0, 0, 1.0f);
    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        const PicoLED::Color expected =
            lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), phaseIndex + index, options);
        TEST_ASSERT_TRUE(surface.pixels()[index] == expected);
    }
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_colorloop_effect_applies_phase_offset_fraction_to_palette_scroll);
    RUN_TEST(test_colorloop_effect_blend_amount_desaturates_toward_white);
    RUN_TEST(test_colorloop_effect_scale_palette_applies_render_length_to_sampling_domain);
    return UNITY_END();
}