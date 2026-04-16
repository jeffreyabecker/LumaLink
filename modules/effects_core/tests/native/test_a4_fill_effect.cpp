#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Palette.h"
#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectParameters.h"
#include "modules/effects_core/firmware/effects/FillEffect.h"
#include "modules/effects_core/firmware/effects/BlendMode.h"
#include "modules/effects_core/firmware/effects/WrapMode.h"
#include "modules/effects_core/firmware/PaletteCatalogStore.h"

namespace
{

class PixelSurface
{
  public:
    explicit PixelSurface(const size_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

    lw::PixelView<lw::Color>& view() { return view_; }

    const std::vector<lw::Color>& pixels() const { return pixels_; }

  private:
     lw::PixelView<lw::Color>::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

     std::span<lw::PixelView<lw::Color>::ChunkType> makeChunkSpan() { return {chunks_.data(), chunks_.size()}; }

    std::vector<lw::Color> pixels_{};
    std::vector<lw::PixelView<lw::Color>::ChunkType> chunks_{};
    lw::PixelView<lw::Color> view_;
};

class TrackingPalette final : public lumalink::RuntimePaletteInterface
{
  public:
    TrackingPalette()
        : lumalink::RuntimePaletteInterface(0x54524143u),
          palette_(lumalink::RuntimePalette::parse(lumalink::makeFullRangeStopPaletteSource("000000", "FFFFFF").c_str()))
    {
    }

     StopsView stops() const override { return palette_.stops(); }

    void update(const uint32_t step) override
    {
        ++updateCallCount;
        lastStep = step;
    }

    uint32_t updateCallCount = 0;
    uint32_t lastStep = 0;

  private:
    lumalink::RuntimePalette palette_;
};

lumalink::render::EffectParameterValue makeIntValue(const int32_t value)
{
    return lumalink::render::EffectParameterValue{value};
}

lumalink::render::EffectParameterValue makeFloatValue(const float value)
{
    return lumalink::render::EffectParameterValue{value};
}

lumalink::render::EffectParameterValue makeEnumValue(const char* value)
{
    return lumalink::render::EffectParameterValue{std::string(value)};
}

lumalink::render::EffectParameterValue makeBoolValue(const bool value)
{
    return lumalink::render::EffectParameterValue{value};
}

float durationSecondsFromLegacyRate(const float legacyRate, const uint32_t millisecondsPerTick = 33U)
{
    if (!(legacyRate > 0.0f))
    {
        return 0.0f;
    }

    return 65536.0f / (legacyRate * (1000.0f / static_cast<float>(millisecondsPerTick)));
}

lumalink::render::EffectRenderingContext
makeTimingContext(const uint32_t positionUnits, const uint32_t renderSequence = 0U, const uint32_t tickQuantum = 1U)
{
    const uint32_t quantum = tickQuantum == 0U ? 1U : tickQuantum;
    return lumalink::render::EffectRenderingContext{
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
    lumalink::render::FillEffect effect{};
    lumalink::RuntimePalette palette =
        lumalink::RuntimePalette::parse(lumalink::makeFullRangeStopPaletteSource("000033", "00FFCC").c_str());
    PixelSurface surface(4);

    const lumalink::render::EffectRenderingContext timingContext = makeTimingContext(0U, 0U);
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
    lumalink::render::FillEffect effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(4);

    const uint32_t positionUnits = static_cast<uint32_t>(lumalink::PaletteDomainMaxIndex);
    const lumalink::render::EffectRenderingContext timingContext = makeTimingContext(positionUnits, positionUnits);
    (void)effect.render(surface.view(), palette, timingContext);
    const size_t expectedPhaseOffset = lumalink::render::effects_helper::computeTickPalettePhaseIndex(
        timingContext, lumalink::render::effects_helper::rateFromWholeUnits(256));

    std::vector<lw::Color> expected(4);
    lw::colors::palettes::PaletteSampleOptions<lw::Color> sampleOptions;
    sampleOptions.wrapMode = lw::colors::palettes::WrapMode::Circular;
    const size_t written = lw::colors::palettes::samplePalette(palette, expectedPhaseOffset, expected, sampleOptions);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(written));
    assertPixelsEqual(surface.pixels(), expected);
}

void test_fill_effect_equal_relative_phase_progress_matches_across_scaled_phase_spans()
{
    lumalink::render::FillEffect fastEffect{};
    lumalink::render::FillEffect slowEffect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> fastParameters = {
        {lumalink::render::effects_helper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
    };
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> slowParameters = {
        {lumalink::render::effects_helper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(128.0f))},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    fastEffect.setParameters(fastParameters, parameterContext);
    slowEffect.setParameters(slowParameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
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
    lumalink::render::FillEffect fineTickEffect{};
    lumalink::render::FillEffect coarseTickEffect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    fineTickEffect.setParameters(parameters, parameterContext);
    coarseTickEffect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface fastSurface(4);
    PixelSurface coarseSurface(4);

    (void)fineTickEffect.render(fastSurface.view(), palette, makeTimingContext(125U, 125U, 1U));
    (void)coarseTickEffect.render(coarseSurface.view(), palette, makeTimingContext(625U, 25U, 5U));

    assertPixelsEqual(fastSurface.pixels(), coarseSurface.pixels());
}

void test_fill_effect_parameter_updates_preserve_existing_sampling_settings()
{
    lumalink::render::FillEffect effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
        {lumalink::render::effects_helper::WrapModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::WrapModeClamp.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    parameters = {
        {lumalink::render::effects_helper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
    };
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(4);

    const uint32_t positionUnits = 128U;
    const lumalink::render::EffectRenderingContext timingContext = makeTimingContext(positionUnits, positionUnits);
    (void)effect.render(surface.view(), palette, timingContext);
    const size_t expectedPhaseOffset = lumalink::render::effects_helper::computeTickPalettePhaseIndex(
        timingContext, lumalink::render::effects_helper::rateFromWholeUnits(256));

    std::vector<lw::Color> expected(4);
    lw::colors::palettes::PaletteSampleOptions<lw::Color> sampleOptions;
    sampleOptions.wrapMode = lw::colors::palettes::WrapMode::Clamp;
    const size_t written = lw::colors::palettes::samplePalette(palette, expectedPhaseOffset, expected, sampleOptions);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(written));
    assertPixelsEqual(surface.pixels(), expected);
}

void test_fill_effect_scale_palette_sets_scaled_sample_count_for_direct_fill_sampling()
{
    lumalink::render::FillEffect effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
        {lumalink::render::effects_helper::ScalePaletteParameterId, makeBoolValue(true)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(4);

    const uint32_t positionUnits = static_cast<uint32_t>(lumalink::PaletteDomainMaxIndex);
    const lumalink::render::EffectRenderingContext timingContext = makeTimingContext(positionUnits, positionUnits);
    (void)effect.render(surface.view(), palette, timingContext);
    const size_t expectedPhaseOffset = lumalink::render::effects_helper::computeTickPalettePhaseIndex(
        timingContext, lumalink::render::effects_helper::rateFromWholeUnits(256));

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
    lumalink::render::FillEffect effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::PaletteStepParameterId, makeIntValue(7)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    TrackingPalette palette;
    PixelSurface surface(2);

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    TEST_ASSERT_EQUAL_UINT32(1, palette.updateCallCount);
    TEST_ASSERT_EQUAL_UINT32(7, palette.lastStep);
}

void test_fill_effect_applies_all_wrap_mode_options()
{
    for (const auto& option : lumalink::render::effects_helper::WrapModeMapping)
    {
        lumalink::render::FillEffect effect{};
        std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
            {lumalink::render::effects_helper::ScrollRateParameterId, makeIntValue(0)},
            {lumalink::render::effects_helper::WrapModeParameterId, makeEnumValue(option.first.data())},
            {lumalink::render::effects_helper::BlendModeParameterId,
             makeEnumValue(lumalink::render::effects_helper::BlendModeLinear.data())},
            {lumalink::render::effects_helper::ScalePaletteParameterId, makeBoolValue(false)},
            {lumalink::render::effects_helper::PaletteStepParameterId, makeIntValue(0)},
        };
        lumalink::render::EffectRenderingContext parameterContext{};
        effect.setParameters(parameters, parameterContext);

        lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
            (std::string("0,000000|127,FF0000|") +
             std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
                .c_str());
        PixelSurface surface(7);

        const lumalink::render::EffectRenderingContext timingContext = makeTimingContext(0U, 0U);
        (void)effect.render(surface.view(), palette, timingContext);

        std::vector<lw::Color> expected(7);
        lw::colors::palettes::PaletteSampleOptions<lw::Color> sampleOptions;
        sampleOptions.wrapMode = option.second;
        sampleOptions.blendMode = lw::colors::palettes::BlendMode::Linear;
        const size_t written = lw::colors::palettes::samplePalette(palette, static_cast<size_t>(0), expected, sampleOptions);
        TEST_ASSERT_EQUAL_UINT32(7, static_cast<uint32_t>(written));
        assertPixelsEqual(surface.pixels(), expected);
    }
}

void test_fill_effect_applies_all_blend_mode_options()
{
    for (const auto& option : lumalink::render::effects_helper::BlendModeMapping)
    {
        lumalink::render::FillEffect effect{};
        std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
            {lumalink::render::effects_helper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
            {lumalink::render::effects_helper::WrapModeParameterId,
             makeEnumValue(lumalink::render::effects_helper::WrapModeCircular.data())},
            {lumalink::render::effects_helper::BlendModeParameterId, makeEnumValue(option.first.data())},
            {lumalink::render::effects_helper::ScalePaletteParameterId, makeBoolValue(true)},
            {lumalink::render::effects_helper::PaletteStepParameterId, makeIntValue(0)},
        };
        lumalink::render::EffectRenderingContext parameterContext{};
        effect.setParameters(parameters, parameterContext);

        lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
            (std::string("0,000000|256,00FF00|512,0000FF|") +
             std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
                .c_str());
        PixelSurface surface(9);

        const lumalink::render::EffectRenderingContext timingContext = makeTimingContext(37U, 37U);
        (void)effect.render(surface.view(), palette, timingContext);
        const size_t expectedPhaseOffset = lumalink::render::effects_helper::computeTickPalettePhaseIndex(
            timingContext, lumalink::render::effects_helper::rateFromWholeUnits(256));

        std::vector<lw::Color> expected(9);
        lw::colors::palettes::PaletteSampleOptions<lw::Color> sampleOptions;
        sampleOptions.wrapMode = lw::colors::palettes::WrapMode::Circular;
        sampleOptions.blendMode = option.second;
        sampleOptions.scaledSampleCount = expected.size();
        const size_t written = lw::colors::palettes::samplePalette(palette, expectedPhaseOffset, expected, sampleOptions);
        TEST_ASSERT_EQUAL_UINT32(9, static_cast<uint32_t>(written));
        assertPixelsEqual(surface.pixels(), expected);
    }
}

void test_fill_effect_scale_palette_false_leaves_scaled_sample_count_disabled()
{
    lumalink::render::FillEffect effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
        {lumalink::render::effects_helper::ScalePaletteParameterId, makeBoolValue(false)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface surface(4);

    const uint32_t positionUnits = static_cast<uint32_t>(lumalink::PaletteDomainMaxIndex);
    const lumalink::render::EffectRenderingContext timingContext = makeTimingContext(positionUnits, positionUnits);
    (void)effect.render(surface.view(), palette, timingContext);
    const size_t expectedPhaseOffset = lumalink::render::effects_helper::computeTickPalettePhaseIndex(
        timingContext, lumalink::render::effects_helper::rateFromWholeUnits(256));

    std::vector<lw::Color> expected(4);
    lw::colors::palettes::PaletteSampleOptions<lw::Color> sampleOptions;
    sampleOptions.wrapMode = lw::colors::palettes::WrapMode::Circular;
    sampleOptions.blendMode = lw::colors::palettes::BlendMode::Linear;
    const size_t written = lw::colors::palettes::samplePalette(palette, expectedPhaseOffset, expected, sampleOptions);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(written));
    assertPixelsEqual(surface.pixels(), expected);
}

void test_fill_effect_palette_step_accepts_boundary_values_when_scrolling()
{
    for (const uint32_t step : {0U, static_cast<uint32_t>(lumalink::PaletteDomainMaxIndex)})
    {
        lumalink::render::FillEffect effect{};
        std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
            {lumalink::render::effects_helper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
            {lumalink::render::effects_helper::PaletteStepParameterId, makeIntValue(static_cast<int32_t>(step))},
        };
        lumalink::render::EffectRenderingContext parameterContext{};
        effect.setParameters(parameters, parameterContext);

        TrackingPalette palette;
        PixelSurface surface(2);

        (void)effect.render(surface.view(), palette, makeTimingContext(1U, 1U));

        TEST_ASSERT_EQUAL_UINT32(1, palette.updateCallCount);
        TEST_ASSERT_EQUAL_UINT32(step, palette.lastStep);
    }
}

void test_fill_effect_zero_scroll_rate_freezes_palette_step_advancement()
{
    lumalink::render::FillEffect effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ScrollRateParameterId, makeIntValue(0)},
        {lumalink::render::effects_helper::PaletteStepParameterId, makeIntValue(7)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    TrackingPalette palette;
    PixelSurface surface(2);

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    TEST_ASSERT_EQUAL_UINT32(1, palette.updateCallCount);
    TEST_ASSERT_EQUAL_UINT32(0, palette.lastStep);
}

void test_fill_effect_zero_scroll_rate_with_circular_wrap_is_motionless()
{
    lumalink::render::FillEffect effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ScrollRateParameterId, makeIntValue(0)},
        {lumalink::render::effects_helper::WrapModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::WrapModeCircular.data())},
        {lumalink::render::effects_helper::ScalePaletteParameterId, makeBoolValue(true)},
        {lumalink::render::effects_helper::PaletteStepParameterId, makeIntValue(3)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface firstSurface(8);
    PixelSurface laterSurface(8);

    (void)effect.render(firstSurface.view(), palette, makeTimingContext(0U, 0U));
    (void)effect.render(laterSurface.view(), palette, makeTimingContext(1024U, 1024U));

    assertPixelsEqual(laterSurface.pixels(), firstSurface.pixels());
}

void test_fill_effect_zero_scroll_rate_float_value_is_motionless_over_many_ticks()
{
    lumalink::render::FillEffect effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ScrollRateParameterId, makeFloatValue(0.0f)},
        {lumalink::render::effects_helper::WrapModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::WrapModeCircular.data())},
        {lumalink::render::effects_helper::BlendModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BlendModeSmoothstep.data())},
        {lumalink::render::effects_helper::ScalePaletteParameterId, makeBoolValue(true)},
        {lumalink::render::effects_helper::PaletteStepParameterId, makeIntValue(3)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface firstSurface(8);
    PixelSurface laterSurfaceA(8);
    PixelSurface laterSurfaceB(8);

    (void)effect.render(firstSurface.view(), palette, makeTimingContext(0U, 0U));
    (void)effect.render(laterSurfaceA.view(), palette, makeTimingContext(37U, 37U));
    (void)effect.render(laterSurfaceB.view(), palette, makeTimingContext(4096U, 4096U));

    assertPixelsEqual(laterSurfaceA.pixels(), firstSurface.pixels());
    assertPixelsEqual(laterSurfaceB.pixels(), firstSurface.pixels());
}

void test_fill_effect_skip_safe_produces_identical_pixels_at_hint_stride()
{
    lumalink::render::FillEffect continuousEffect{};
    lumalink::render::FillEffect skippedEffect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ScrollRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(256.0f))},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    continuousEffect.setParameters(parameters, parameterContext);
    skippedEffect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette continuousPalette = lumalink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    lumalink::RuntimePalette skippedPalette = lumalink::RuntimePalette::parse(
        (std::string("0,000000|127,FF0000|") +
         std::to_string(static_cast<unsigned long long>(lumalink::PaletteDomainMaxIndex)) + ",FFFFFF")
            .c_str());
    PixelSurface continuousSurface(4);
    PixelSurface skippedSurface(4);

    const lumalink::render::EffectRenderingContext firstTimingContext = makeTimingContext(0U, 0U);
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
        uint32_t paletteStep = lumalink::render::effects_helper::DefaultPaletteStep;
    };

    class SamplingSettingsApplicator
        : public lumalink::render::effects_helper::DynamicSettingsApplicator<SamplingSettings>
    {
      public:
        SamplingSettingsApplicator()
            : lumalink::render::effects_helper::DynamicSettingsApplicator<SamplingSettings>(makeApplicators())
        {
        }

      private:
         static lumalink::render::effects_helper::ParameterApplicatorMap<SamplingSettings> makeApplicators()
        {
            return lumalink::render::effects_helper::ParameterApplicatorBuilder<SamplingSettings>()
                .addEnumValue(lumalink::render::effects_helper::WrapModeParameterId,
                              std::span<const std::pair<std::string_view, lw::colors::palettes::WrapMode>>(
                                  lumalink::render::effects_helper::WrapModeMapping),
                              lw::colors::palettes::WrapMode::Circular,
                              [](SamplingSettings& settings, const lw::colors::palettes::WrapMode value)
                              { settings.samplingOptions.wrapMode = value; })
                .addEnumValue(lumalink::render::effects_helper::BlendModeParameterId,
                              std::span<const std::pair<std::string_view, lw::colors::palettes::BlendMode>>(
                                  lumalink::render::effects_helper::BlendModeMapping),
                              lw::colors::palettes::BlendMode::Linear,
                              [](SamplingSettings& settings, const lw::colors::palettes::BlendMode value)
                              { settings.samplingOptions.blendMode = value; })
                .addBoolValue(lumalink::render::effects_helper::ScalePaletteParameterId,
                              [](SamplingSettings& settings, const bool value) { settings.scalePalette = value; })
                .addParsedValue<uint32_t>(lumalink::render::effects_helper::PaletteStepParameterId,
                                          &lumalink::render::effects_helper::readPaletteStepValue,
                                          [](SamplingSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
    };

    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::WrapModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::WrapModeMirror.data())},
        {lumalink::render::effects_helper::BlendModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BlendModeCosine.data())},
        {lumalink::render::effects_helper::ScalePaletteParameterId, makeBoolValue(true)},
        {lumalink::render::effects_helper::PaletteStepParameterId, makeIntValue(5)},
    };

    lumalink::render::EffectRenderingContext parameterContext{};
    const SamplingSettings settings = SamplingSettingsApplicator().apply(
        std::span<std::pair<std::string_view, lumalink::render::EffectParameterValue>>(parameters), parameterContext);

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
    RUN_TEST(test_fill_effect_scale_palette_false_leaves_scaled_sample_count_disabled);
    RUN_TEST(test_fill_effect_applies_all_wrap_mode_options);
    RUN_TEST(test_fill_effect_applies_all_blend_mode_options);
    RUN_TEST(test_fill_effect_palette_step_controls_palette_advancement);
    RUN_TEST(test_fill_effect_palette_step_accepts_boundary_values_when_scrolling);
    RUN_TEST(test_fill_effect_zero_scroll_rate_freezes_palette_step_advancement);
    RUN_TEST(test_fill_effect_zero_scroll_rate_with_circular_wrap_is_motionless);
    RUN_TEST(test_fill_effect_zero_scroll_rate_float_value_is_motionless_over_many_ticks);
    RUN_TEST(test_fill_effect_skip_safe_produces_identical_pixels_at_hint_stride);
    RUN_TEST(test_effects_helper_parses_palette_sample_options_when_settings_expose_sampling_options);
    return UNITY_END();
}

int run_test_a4_fill_effect()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
