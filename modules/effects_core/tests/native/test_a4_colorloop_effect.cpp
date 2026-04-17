#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "colors/Color.h"
#include "colors/palette/Sampling.h"
#include "core/PixelView.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/ColorLoopEffect.h"
#include "modules/effects_core/firmware/CatalogManager.h"
#include "PixelSurface.h"
#include "render/PaletteDomainCompat.h"

namespace
{

using lumalink::test::PixelSurface;

} // namespace

void test_colorloop_effect_applies_phase_offset_fraction_to_palette_scroll()
{
    lumalink::effects::ColorLoopEffect effect{};
    const lumalink::effects::ColorLoopSettingsPublic parameters{
        .scrollDurationSeconds = 0.0f,
        .phaseOffsetFraction = 0.5f,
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
        lumalink::effects::computeTickPalettePhaseIndex(
            lumalink::render::EffectRenderingContext{.renderSequence = 0},
            lumalink::effects::rendering_rate_t::zero(),
            lumalink::effects::sanitizeUnitIntervalU16(0.5f)),
        options);
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
}

void test_colorloop_effect_scale_palette_applies_render_length_to_sampling_domain()
{
    lumalink::effects::ColorLoopEffect effect{};
    const lumalink::effects::ColorLoopSettingsPublic parameters{
        .scrollDurationSeconds = 0.0f,
        .phaseOffsetFraction = 1.0f,
        .scalePalette = true,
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

    const size_t phaseIndex = lumalink::effects::computeTickPalettePhaseIndex(
        lumalink::render::EffectRenderingContext{.renderSequence = 0},
        lumalink::effects::rendering_rate_t::zero(),
        lumalink::effects::sanitizeUnitIntervalU16(1.0f));

    const lw::Color expected = lw::colors::palettes::samplePaletteAt<lw::Color>(palette.stops(), phaseIndex, options);

    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        TEST_ASSERT_TRUE(surface.pixels()[index] == expected);
    }
}
void test_colorloop_effect_renders_different_colors_over_time_with_nonzero_scroll_rate(){
        lumalink::effects::ColorLoopEffect effect{};
        const lumalink::effects::ColorLoopSettingsPublic parameters{
            .scrollDurationSeconds = 2.0f,
            .phaseOffsetFraction = 0.0f,
            .scalePalette = false,
        };
        lumalink::render::EffectRenderingContext parameterContext{};
        effect.setParameters(parameters, parameterContext);
    
        lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
            (std::string("0,000000|127,00FF00|") +
            std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
                .c_str());
        PixelSurface surface(1);
    
        (void)effect.render(surface.view(), palette,
                            lumalink::render::EffectRenderingContext{.renderSequence = 0, .tickIndex = 0});
    
        const lw::Color firstColor = surface.pixels()[0];
    
        (void)effect.render(surface.view(), palette,
                            lumalink::render::EffectRenderingContext{.renderSequence = 1, .tickIndex = 1});
    
        const lw::Color secondColor = surface.pixels()[0];
    
        TEST_ASSERT_FALSE(firstColor == secondColor);
}

void test_colorloop_effect_renders_uniform_color_across_entire_surface()
{
    lumalink::effects::ColorLoopEffect effect{};
    const lumalink::effects::ColorLoopSettingsPublic parameters{
        .scrollDurationSeconds = 2.0f,
        .phaseOffsetFraction = 0.25f,
        .scalePalette = false,
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
        (std::string("0,000000|127,00FF00|") +
         std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(16);

    (void)effect.render(surface.view(), palette,
                        lumalink::render::EffectRenderingContext{.renderSequence = 42, .tickIndex = 42});

    const lw::Color expected = surface.pixels()[0];
    for (size_t index = 1; index < surface.pixels().size(); ++index)
    {
        TEST_ASSERT_TRUE(surface.pixels()[index] == expected);
    }
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_colorloop_effect_applies_phase_offset_fraction_to_palette_scroll);
    RUN_TEST(test_colorloop_effect_scale_palette_applies_render_length_to_sampling_domain);
    RUN_TEST(test_colorloop_effect_renders_uniform_color_across_entire_surface);
    RUN_TEST(test_colorloop_effect_renders_different_colors_over_time_with_nonzero_scroll_rate);
    return UNITY_END();
}

int run_test_a4_colorloop_effect()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
