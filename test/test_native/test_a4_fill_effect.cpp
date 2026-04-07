#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "ColorTypes.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Palette.h"
#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectParameters.h"
#include "render/FillEffect.h"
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

class TrackingPalette final : public LumaLink::RuntimePaletteInterface
{
  public:
    TrackingPalette()
        : LumaLink::RuntimePaletteInterface(0x54524143u),
          palette_(LumaLink::RuntimePalette::parse(LumaLink::makeFullRangeStopPaletteSource("000000", "FFFFFF").c_str()))
    {
    }

    [[nodiscard]] StopsView stops() const override { return palette_.stops(); }

    void update(const uint32_t step) override
    {
        ++updateCallCount;
        lastStep = step;
    }

    uint32_t updateCallCount = 0;
    uint32_t lastStep = 0;

  private:
    LumaLink::RuntimePalette palette_;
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

LumaLink::Render::EffectParameterValue makeBoolValue(const bool value)
{
    return LumaLink::Render::EffectParameterValue{value};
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

void assertPixelsEqual(const std::vector<lw::Color>& actual, const std::vector<lw::Color>& expected)
{
    TEST_ASSERT_EQUAL_UINT32(expected.size(), actual.size());
    for (size_t index = 0; index < expected.size(); ++index)
    {
        TEST_ASSERT_TRUE(actual[index] == expected[index]);
    }
}

} // namespace

void test_fill_effect_matches_legacy_default_fill_when_motion_is_zero()
{
    LumaLink::Render::FillEffect effect{};
    LumaLink::RuntimePalette palette =
        LumaLink::RuntimePalette::parse(LumaLink::makeFullRangeStopPaletteSource("000033", "00FFCC").c_str());
    PixelSurface surface(4);

    const LumaLink::Render::EffectRenderingContext timingContext = makeTimingContext(0U, 0U);
    (void)effect.render(surface.view(), palette, timingContext);
    const uint32_t scheduleHintTicks = effect.computeScheduleHint(timingContext);
    TEST_ASSERT_EQUAL_UINT32(6U, scheduleHintTicks);

    std::vector<lw::Color> expected(4);
    const size_t written = lw::colors::palettes::samplePalette(palette, static_cast<size_t>(0), expected);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(written));
    assertPixelsEqual(surface.pixels(), expected);
}

void test_fill_effect_phase_rate_scrolls_palette_sampling_over_time()
{
    LumaLink::Render::FillEffect effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(LumaLink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(4);

    const uint32_t positionUnits = static_cast<uint32_t>(LumaLink::PaletteDomainMaxIndex);
    const LumaLink::Render::EffectRenderingContext timingContext = makeTimingContext(positionUnits, positionUnits);
    (void)effect.render(surface.view(), palette, timingContext);
    const size_t expectedPhaseOffset = LumaLink::Render::EffectsHelper::computeTickPalettePhaseIndex(
        timingContext, LumaLink::Render::EffectsHelper::rateFromWholeUnits(256));

    std::vector<lw::Color> expected(4);
    lw::colors::palettes::PaletteSampleOptions<lw::Color> sampleOptions;
    sampleOptions.wrapMode = lw::colors::palettes::WrapMode::Circular;
    const size_t written = lw::colors::palettes::samplePalette(palette, expectedPhaseOffset, expected, sampleOptions);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(written));
    assertPixelsEqual(surface.pixels(), expected);
}

void test_fill_effect_equal_relative_phase_progress_matches_across_scaled_phase_spans()
{
    LumaLink::Render::FillEffect fastEffect{};
    LumaLink::Render::FillEffect slowEffect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> fastParameters = {
        {LumaLink::Render::EffectsHelper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
    };
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> slowParameters = {
        {LumaLink::Render::EffectsHelper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(128.0f))},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    fastEffect.setParameters(fastParameters, parameterContext);
    slowEffect.setParameters(slowParameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(LumaLink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface fastSurface(4);
    PixelSurface slowSurface(4);

    // rate=256 at tick=64: phaseU16 = 64*256 = 16384
    // rate=128 at tick=128: phaseU16 = 128*128 = 16384 — same phase, same output expected
    (void)fastEffect.render(fastSurface.view(), palette, makeTimingContext(64U, 64U));
    (void)slowEffect.render(slowSurface.view(), palette, makeTimingContext(128U, 128U));

    assertPixelsEqual(fastSurface.pixels(), slowSurface.pixels());
}

void test_fill_effect_matches_equal_tick_position_across_different_tick_quanta()
{
    LumaLink::Render::FillEffect fineTickEffect{};
    LumaLink::Render::FillEffect coarseTickEffect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    fineTickEffect.setParameters(parameters, parameterContext);
    coarseTickEffect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(LumaLink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface fastSurface(4);
    PixelSurface coarseSurface(4);

    (void)fineTickEffect.render(fastSurface.view(), palette, makeTimingContext(125U, 125U, 1U));
    (void)coarseTickEffect.render(coarseSurface.view(), palette, makeTimingContext(625U, 25U, 5U));

    assertPixelsEqual(fastSurface.pixels(), coarseSurface.pixels());
}

void test_fill_effect_parameter_updates_preserve_existing_sampling_settings()
{
    LumaLink::Render::FillEffect effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
        {LumaLink::Render::EffectsHelper::WrapModeParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::WrapModeClamp.data())},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    parameters = {
        {LumaLink::Render::EffectsHelper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
    };
    effect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(LumaLink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(4);

    const uint32_t positionUnits = 128U;
    const LumaLink::Render::EffectRenderingContext timingContext = makeTimingContext(positionUnits, positionUnits);
    (void)effect.render(surface.view(), palette, timingContext);
    const size_t expectedPhaseOffset = LumaLink::Render::EffectsHelper::computeTickPalettePhaseIndex(
        timingContext, LumaLink::Render::EffectsHelper::rateFromWholeUnits(256));

    std::vector<lw::Color> expected(4);
    lw::colors::palettes::PaletteSampleOptions<lw::Color> sampleOptions;
    sampleOptions.wrapMode = lw::colors::palettes::WrapMode::Clamp;
    const size_t written = lw::colors::palettes::samplePalette(palette, expectedPhaseOffset, expected, sampleOptions);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(written));
    assertPixelsEqual(surface.pixels(), expected);
}

void test_fill_effect_scale_palette_sets_scaled_sample_count_for_direct_fill_sampling()
{
    LumaLink::Render::FillEffect effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
        {LumaLink::Render::EffectsHelper::ScalePaletteParameterId, makeBoolValue(true)},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette palette = LumaLink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(LumaLink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(4);

    const uint32_t positionUnits = static_cast<uint32_t>(LumaLink::PaletteDomainMaxIndex);
    const LumaLink::Render::EffectRenderingContext timingContext = makeTimingContext(positionUnits, positionUnits);
    (void)effect.render(surface.view(), palette, timingContext);
    const size_t expectedPhaseOffset = LumaLink::Render::EffectsHelper::computeTickPalettePhaseIndex(
        timingContext, LumaLink::Render::EffectsHelper::rateFromWholeUnits(256));

    std::vector<lw::Color> expected(4);
    lw::colors::palettes::PaletteSampleOptions<lw::Color> sampleOptions;
    sampleOptions.wrapMode = lw::colors::palettes::WrapMode::Circular;
    sampleOptions.blendMode = lw::colors::palettes::BlendMode::Linear;
    sampleOptions.scaledSampleCount = expected.size();
    const size_t written = lw::colors::palettes::samplePalette(palette, expectedPhaseOffset, expected, sampleOptions);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(written));
    assertPixelsEqual(surface.pixels(), expected);
}

void test_fill_effect_palette_step_controls_palette_advancement()
{
    LumaLink::Render::FillEffect effect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::PaletteStepParameterId, makeIntValue(7)},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    TrackingPalette palette;
    PixelSurface surface(2);

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    TEST_ASSERT_EQUAL_UINT32(1, palette.updateCallCount);
    TEST_ASSERT_EQUAL_UINT32(7, palette.lastStep);
}

void test_fill_effect_skip_safe_produces_identical_pixels_at_hint_stride()
{
    LumaLink::Render::FillEffect continuousEffect{};
    LumaLink::Render::FillEffect skippedEffect{};
    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
    };
    LumaLink::Render::EffectRenderingContext parameterContext{};
    continuousEffect.setParameters(parameters, parameterContext);
    skippedEffect.setParameters(parameters, parameterContext);

    LumaLink::RuntimePalette continuousPalette = LumaLink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(LumaLink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    LumaLink::RuntimePalette skippedPalette = LumaLink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(LumaLink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface continuousSurface(4);
    PixelSurface skippedSurface(4);

    const LumaLink::Render::EffectRenderingContext firstTimingContext = makeTimingContext(0U, 0U);
    const uint32_t hintStride = continuousEffect.computeScheduleHint(firstTimingContext);
    TEST_ASSERT_EQUAL_UINT32(5U, hintStride);

    for (uint32_t tick = 0; tick <= hintStride; ++tick)
    {
        (void)continuousEffect.render(continuousSurface.view(), continuousPalette, makeTimingContext(tick, tick));
    }

    (void)skippedEffect.render(skippedSurface.view(), skippedPalette, makeTimingContext(hintStride, hintStride));

    assertPixelsEqual(continuousSurface.pixels(), skippedSurface.pixels());
}

void test_effects_helper_parses_palette_sample_options_when_settings_expose_sampling_options()
{
    struct SamplingSettings
    {
        lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptions{};
        bool scalePalette = false;
        uint32_t paletteStep = LumaLink::Render::EffectsHelper::DefaultPaletteStep;
    };

    class SamplingSettingsApplicator
        : public LumaLink::Render::EffectsHelper::DynamicSettingsApplicator<SamplingSettings>
    {
      public:
        SamplingSettingsApplicator()
            : LumaLink::Render::EffectsHelper::DynamicSettingsApplicator<SamplingSettings>(makeApplicators())
        {
        }

      private:
        [[nodiscard]] static LumaLink::Render::EffectsHelper::ParameterApplicatorMap<SamplingSettings> makeApplicators()
        {
            return LumaLink::Render::EffectsHelper::ParameterApplicatorBuilder<SamplingSettings>()
                .addEnumValue(LumaLink::Render::EffectsHelper::WrapModeParameterId,
                              std::span<const std::pair<std::string_view, lw::colors::palettes::WrapMode>>(
                                  LumaLink::Render::EffectsHelper::WrapModeMapping),
                              lw::colors::palettes::WrapMode::Circular,
                              [](SamplingSettings& settings, const lw::colors::palettes::WrapMode value)
                              { settings.samplingOptions.wrapMode = value; })
                .addEnumValue(LumaLink::Render::EffectsHelper::BlendModeParameterId,
                              std::span<const std::pair<std::string_view, lw::colors::palettes::BlendMode>>(
                                  LumaLink::Render::EffectsHelper::BlendModeMapping),
                              lw::colors::palettes::BlendMode::Linear,
                              [](SamplingSettings& settings, const lw::colors::palettes::BlendMode value)
                              { settings.samplingOptions.blendMode = value; })
                .addBoolValue(LumaLink::Render::EffectsHelper::ScalePaletteParameterId,
                              [](SamplingSettings& settings, const bool value) { settings.scalePalette = value; })
                .addParsedValue<uint32_t>(LumaLink::Render::EffectsHelper::PaletteStepParameterId,
                                          &LumaLink::Render::EffectsHelper::readPaletteStepValue,
                                          [](SamplingSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
    };

    std::vector<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>> parameters = {
        {LumaLink::Render::EffectsHelper::WrapModeParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::WrapModeMirror.data())},
        {LumaLink::Render::EffectsHelper::BlendModeParameterId,
         makeEnumValue(LumaLink::Render::EffectsHelper::BlendModeCosine.data())},
        {LumaLink::Render::EffectsHelper::ScalePaletteParameterId, makeBoolValue(true)},
        {LumaLink::Render::EffectsHelper::PaletteStepParameterId, makeIntValue(5)},
    };

    LumaLink::Render::EffectRenderingContext parameterContext{};
    const SamplingSettings settings = SamplingSettingsApplicator().apply(
        std::span<std::pair<std::string_view, LumaLink::Render::EffectParameterValue>>(parameters), parameterContext);

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(lw::colors::palettes::WrapMode::Mirror),
                            static_cast<uint8_t>(settings.samplingOptions.wrapMode));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(lw::colors::palettes::BlendMode::Cosine),
                            static_cast<uint8_t>(settings.samplingOptions.blendMode));
    TEST_ASSERT_TRUE(settings.scalePalette);
    TEST_ASSERT_EQUAL_UINT32(5, settings.paletteStep);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_fill_effect_matches_legacy_default_fill_when_motion_is_zero);
    RUN_TEST(test_fill_effect_phase_rate_scrolls_palette_sampling_over_time);
    RUN_TEST(test_fill_effect_equal_relative_phase_progress_matches_across_scaled_phase_spans);
    RUN_TEST(test_fill_effect_matches_equal_tick_position_across_different_tick_quanta);
    RUN_TEST(test_fill_effect_parameter_updates_preserve_existing_sampling_settings);
    RUN_TEST(test_fill_effect_scale_palette_sets_scaled_sample_count_for_direct_fill_sampling);
    RUN_TEST(test_fill_effect_palette_step_controls_palette_advancement);
    RUN_TEST(test_fill_effect_skip_safe_produces_identical_pixels_at_hint_stride);
    RUN_TEST(test_effects_helper_parses_palette_sample_options_when_settings_expose_sampling_options);
    return UNITY_END();
}

int run_test_a4_fill_effect()
{
    return LumaLink::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
