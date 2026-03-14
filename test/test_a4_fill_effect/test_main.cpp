#include <unity.h>

#include <array>
#include <span>
#include <vector>

#include "ColorTypes.h"
#include "colors/palette/Palette.h"
#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/FillEffect.h"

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

void assertPixelsEqual(const std::vector<PicoLED::Color>& actual, const std::vector<PicoLED::Color>& expected)
{
    TEST_ASSERT_EQUAL_UINT32(expected.size(), actual.size());
    for (size_t index = 0; index < expected.size(); ++index)
    {
        TEST_ASSERT_TRUE(actual[index] == expected[index]);
    }
}

PicoLED::Color complimentaryColor(const PicoLED::Color& color)
{
    return PicoLED::Color{static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['R']),
                          static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['G']),
                          static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['B']),
                          static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['C']),
                          static_cast<PicoLED::Color::ComponentType>(PicoLED::Color::MaxComponent - color['W'])};
}

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_fill_effect_matches_legacy_default_fill_when_motion_is_zero()
{
    PicoLED::Render::FillEffect effect(16);
    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000033|255,00FFCC");
    PixelSurface surface(4);

    const uint32_t delayMs = effect.render(surface.view(), palette, 0);
    TEST_ASSERT_EQUAL_UINT32(16, delayMs);

    std::vector<PicoLED::Color> expected(4);
    const size_t written = lw::colors::palettes::samplePalette(palette, static_cast<size_t>(0), expected);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(written));
    assertPixelsEqual(surface.pixels(), expected);
}

void test_fill_effect_phase_rate_scrolls_palette_sampling_over_time()
{
    PicoLED::Render::FillEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::PhaseRateParameterId, makeIntValue(255)},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,FF0000|255,FFFFFF");
    PixelSurface surface(4);

    const uint32_t frameNumber = PicoLED::Render::FillEffect::AnimationTimeScaleMs;
    (void)effect.render(surface.view(), palette, frameNumber);

    std::vector<PicoLED::Color> expected(4);
    lw::colors::palettes::PaletteSampleOptions<PicoLED::Color> sampleOptions;
    sampleOptions.wrapMode = lw::colors::palettes::WrapMode::Circular;
    const size_t written =
        lw::colors::palettes::samplePalette(palette, static_cast<size_t>(255), expected, sampleOptions);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(written));
    assertPixelsEqual(surface.pixels(), expected);
}

void test_fill_effect_travel_rate_can_wipe_into_black_background()
{
    PicoLED::Render::FillEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::TravelRateParameterId, makeIntValue(255)},
        {PicoLED::Render::EffectsHelper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::color1(PicoLED::Color{65535, 65535, 65535, 0, 0});
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, PicoLED::Render::FillEffect::AnimationTimeScaleMs / 2);

    const PicoLED::Color white{65535, 65535, 65535, 0, 0};
    const PicoLED::Color black{};
    TEST_ASSERT_TRUE(surface.pixels()[0] == white);
    TEST_ASSERT_TRUE(surface.pixels()[1] == white);
    TEST_ASSERT_TRUE(surface.pixels()[2] == black);
    TEST_ASSERT_TRUE(surface.pixels()[3] == black);
}

void test_fill_effect_edge_softness_blends_across_the_travel_seam()
{
    PicoLED::Render::FillEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::TravelRateParameterId, makeIntValue(255)},
        {PicoLED::Render::EffectsHelper::EdgeSoftnessParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::color1(PicoLED::Color{65535, 65535, 65535, 0, 0});
    PixelSurface surface(5);

    (void)effect.render(surface.view(), palette, PicoLED::Render::FillEffect::AnimationTimeScaleMs / 2);

    const PicoLED::Color white{65535, 65535, 65535, 0, 0};
    const PicoLED::Color black{};
    TEST_ASSERT_TRUE(surface.pixels()[0] == white);
    TEST_ASSERT_TRUE(surface.pixels()[4] == black);
    TEST_ASSERT_FALSE(surface.pixels()[2] == white);
    TEST_ASSERT_FALSE(surface.pixels()[2] == black);
}

void test_fill_effect_fill_complimentary_background_inverts_fill_sampling()
{
    PicoLED::Render::FillEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::TravelRateParameterId, makeIntValue(255)},
        {PicoLED::Render::EffectsHelper::EdgeSoftnessParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeFillComplimentary.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,400020|255,008080");
    PixelSurface surface(4);

    (void)effect.render(surface.view(), palette, PicoLED::Render::FillEffect::AnimationTimeScaleMs / 2);

    lw::colors::palettes::PaletteSampleOptions<PicoLED::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;

    const PicoLED::Color backgroundTwo = complimentaryColor(
        lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), static_cast<size_t>(257), options));
    const PicoLED::Color backgroundThree = complimentaryColor(
        lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), static_cast<size_t>(258), options));

    TEST_ASSERT_TRUE(surface.pixels()[2] == backgroundTwo);
    TEST_ASSERT_TRUE(surface.pixels()[3] == backgroundThree);
}

void test_fill_effect_parameter_updates_preserve_existing_sampling_settings()
{
    PicoLED::Render::FillEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::PhaseRateParameterId, makeIntValue(255)},
        {PicoLED::Render::EffectsHelper::WrapModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WrapModeClamp.data())},
    };
    effect.setParameters(parameters);

    parameters = {
        {PicoLED::Render::EffectsHelper::EdgeSoftnessParameterId, makeFloatValue(0.5f)},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,FF0000|255,FFFFFF");
    PixelSurface surface(4);

    const uint32_t frameNumber = PicoLED::Render::FillEffect::AnimationTimeScaleMs;
    (void)effect.render(surface.view(), palette, frameNumber);

    std::vector<PicoLED::Color> expected(4);
    lw::colors::palettes::PaletteSampleOptions<PicoLED::Color> sampleOptions;
    sampleOptions.wrapMode = lw::colors::palettes::WrapMode::Clamp;
    const size_t written =
        lw::colors::palettes::samplePalette(palette, static_cast<size_t>(255), expected, sampleOptions);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(written));
    assertPixelsEqual(surface.pixels(), expected);
}

void test_fill_effect_scale_palette_sets_scaled_sample_count_for_direct_fill_sampling()
{
    PicoLED::Render::FillEffect effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::PhaseRateParameterId, makeIntValue(255)},
        {PicoLED::Render::EffectsHelper::ScalePaletteParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::ScalePaletteOn.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::RuntimePalette::parse("0,000000|127,FF0000|255,FFFFFF");
    PixelSurface surface(4);

    const uint32_t frameNumber = PicoLED::Render::FillEffect::AnimationTimeScaleMs;
    (void)effect.render(surface.view(), palette, frameNumber);

    std::vector<PicoLED::Color> expected(4);
    lw::colors::palettes::PaletteSampleOptions<PicoLED::Color> sampleOptions;
    sampleOptions.wrapMode = lw::colors::palettes::WrapMode::Circular;
    sampleOptions.blendMode = lw::colors::palettes::BlendMode::Linear;
    sampleOptions.scaledSampleCount = expected.size();
    const size_t written =
        lw::colors::palettes::samplePalette(palette, static_cast<size_t>(255), expected, sampleOptions);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(written));
    assertPixelsEqual(surface.pixels(), expected);
}

void test_effects_helper_parses_palette_sample_options_when_settings_expose_sampling_options()
{
    struct SamplingSettings
    {
        lw::colors::palettes::PaletteSampleOptions<PicoLED::Color> samplingOptions{};
        bool scalePalette = false;
    };

    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::WrapModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::WrapModeMirror.data())},
        {PicoLED::Render::EffectsHelper::BlendModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BlendModeCosine.data())},
        {PicoLED::Render::EffectsHelper::ScalePaletteParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::ScalePaletteOn.data())},
    };

    const SamplingSettings settings = PicoLED::Render::EffectsHelper::fillSettingsFromParameters<SamplingSettings>(
        std::span<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>>(parameters));

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(lw::colors::palettes::WrapMode::Mirror),
                            static_cast<uint8_t>(settings.samplingOptions.wrapMode));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(lw::colors::palettes::BlendMode::Cosine),
                            static_cast<uint8_t>(settings.samplingOptions.blendMode));
    TEST_ASSERT_TRUE(settings.scalePalette);
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_fill_effect_matches_legacy_default_fill_when_motion_is_zero);
    RUN_TEST(test_fill_effect_phase_rate_scrolls_palette_sampling_over_time);
    RUN_TEST(test_fill_effect_travel_rate_can_wipe_into_black_background);
    RUN_TEST(test_fill_effect_edge_softness_blends_across_the_travel_seam);
    RUN_TEST(test_fill_effect_fill_complimentary_background_inverts_fill_sampling);
    RUN_TEST(test_fill_effect_parameter_updates_preserve_existing_sampling_settings);
    RUN_TEST(test_fill_effect_scale_palette_sets_scaled_sample_count_for_direct_fill_sampling);
    RUN_TEST(test_effects_helper_parses_palette_sample_options_when_settings_expose_sampling_options);
    return UNITY_END();
}