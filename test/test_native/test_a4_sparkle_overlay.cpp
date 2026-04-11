#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <span>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "render/EffectParameters.h"
#include "render/PaletteDomainCompat.h"
#include "modules/effects_core/firmware/effects/SparkleOverlay.h"
#include "TestPaletteFactories.h"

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

lumalink::render::EffectParameterValue makeEnumValue(const char* value)
{
    return lumalink::render::EffectParameterValue{std::string(value)};
}

float durationSecondsFromLegacyRate(const float legacyRate, const uint32_t millisecondsPerTick = 33U)
{
    if (!(legacyRate > 0.0f))
    {
        return 0.0f;
    }

    return 65536.0f / (legacyRate * (1000.0f / static_cast<float>(millisecondsPerTick)));
}

void fillSurface(PixelSurface& surface, const lw::Color& color)
{
    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        surface.view()[index] = color;
    }
}

uint32_t hash32(uint32_t value)
{
    value += 0x9E3779B9u;
    value = (value ^ (value >> 16U)) * 0x85EBCA6Bu;
    value = (value ^ (value >> 13U)) * 0xC2B2AE35u;
    return value ^ (value >> 16U);
}

bool isSparkActive(const size_t pixelIndex, const uint32_t sparkleBucket, const float density)
{
    const uint16_t densityThreshold = lumalink::render::effects_helper::sanitizeUnitIntervalU16(density);
    if (densityThreshold == 0U)
    {
        return false;
    }

    if (densityThreshold == 65535U)
    {
        return true;
    }

    const uint32_t mixed = hash32(static_cast<uint32_t>(pixelIndex) * 0x27D4EB2Du ^ sparkleBucket ^
                                  lumalink::render::SparkleOverlay::SyncTypeCode);
    return static_cast<uint16_t>(mixed >> 16U) < densityThreshold;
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

lw::Color scaleColor(const lw::Color& color, const float level)
{
    const uint16_t factor = lumalink::render::effects_helper::sanitizeUnitIntervalU16(level);
    return lw::Color{
        lumalink::render::effects_helper::scaleUnitU16(color['R'], factor),
        lumalink::render::effects_helper::scaleUnitU16(color['G'], factor),
        lumalink::render::effects_helper::scaleUnitU16(color['B'], factor),
        lumalink::render::effects_helper::scaleUnitU16(color['C'], factor),
        lumalink::render::effects_helper::scaleUnitU16(color['W'], factor),
    };
}

} // namespace

void test_sparkle_overlay_with_zero_density_outputs_scaled_background_only()
{
    lumalink::render::SparkleOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ChurnRateParameterId, makeIntValue(10)},
        {lumalink::render::effects_helper::DensityParameterId, makeFloatValue(0.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeFill.data())},
        {lumalink::render::effects_helper::BackgroundLevelParameterId, makeFloatValue(0.5f)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{0, 8000, 0, 0, 0});
    PixelSurface surface(2);
    fillSurface(surface, lw::Color{5000, 0, 0, 0, 0});

    const lumalink::render::EffectRenderingContext timingContext = makeTimingContext(0U, 0U);
    (void)effect.render(surface.view(), palette, timingContext);
    const uint32_t scheduleHintTicks = effect.computeScheduleHint(timingContext);
    TEST_ASSERT_EQUAL_UINT32(1U, scheduleHintTicks);

    const lw::Color expected = scaleColor(lw::Color{0, 8000, 0, 0, 0}, 0.5f);
    TEST_ASSERT_TRUE(surface.pixels()[0] == expected);
    TEST_ASSERT_TRUE(surface.pixels()[1] == expected);
}

void test_sparkle_overlay_with_full_density_preserves_foreground()
{
    lumalink::render::SparkleOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ChurnRateParameterId, makeIntValue(10)},
        {lumalink::render::effects_helper::DensityParameterId, makeFloatValue(1.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeWhite.data())},
        {lumalink::render::effects_helper::BackgroundLevelParameterId, makeFloatValue(1.0f)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{});
    PixelSurface surface(3);
    fillSurface(surface, lw::Color{7000, 1000, 0, 0, 0});

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    const lw::Color expectedForeground{7000, 1000, 0, 0, 0};

    for (const lw::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == expectedForeground);
    }
}

void test_sparkle_overlay_with_zero_spawn_rate_disables_spark_generation()
{
    lumalink::render::SparkleOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ChurnRateParameterId, makeIntValue(0)},
        {lumalink::render::effects_helper::DensityParameterId, makeFloatValue(1.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeFill.data())},
        {lumalink::render::effects_helper::BackgroundLevelParameterId, makeFloatValue(0.5f)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{0, 8000, 0, 0, 0});
    PixelSurface surface(3);
    fillSurface(surface, lw::Color{7000, 1000, 0, 0, 0});

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    const lw::Color expected = scaleColor(lw::Color{0, 8000, 0, 0, 0}, 0.5f);
    for (const lw::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == expected);
    }
}

void test_sparkle_overlay_uses_bucketed_deterministic_mask()
{
    lumalink::render::SparkleOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ChurnRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(10.0f))},
        {lumalink::render::effects_helper::DensityParameterId, makeFloatValue(0.5f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeBlack.data())},
        {lumalink::render::effects_helper::BackgroundLevelParameterId, makeFloatValue(0.0f)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{});
    PixelSurface earlySurface(6);
    PixelSurface heldSurface(6);
    PixelSurface laterSurface(6);
    fillSurface(earlySurface, lw::Color{9000, 0, 0, 0, 0});
    fillSurface(heldSurface, lw::Color{9000, 0, 0, 0, 0});
    fillSurface(laterSurface, lw::Color{9000, 0, 0, 0, 0});

    (void)effect.render(earlySurface.view(), palette, makeTimingContext(0U, 0U));
    (void)effect.render(heldSurface.view(), palette, makeTimingContext(0U, 9U));
    (void)effect.render(laterSurface.view(), palette, makeTimingContext(1U, 10U));

    for (size_t index = 0; index < earlySurface.pixels().size(); ++index)
    {
        const lw::Color expectedEarly = isSparkActive(index, 0U, 0.5f) ? lw::Color{9000, 0, 0, 0, 0} : lw::Color{};
        const lw::Color expectedLater = isSparkActive(index, 10U, 0.5f) ? lw::Color{9000, 0, 0, 0, 0} : lw::Color{};

        TEST_ASSERT_TRUE(earlySurface.pixels()[index] == expectedEarly);
        TEST_ASSERT_TRUE(heldSurface.pixels()[index] == expectedEarly);
        TEST_ASSERT_TRUE(laterSurface.pixels()[index] == expectedLater);
    }
}

void test_sparkle_overlay_matches_equal_tick_position_across_different_tick_quanta()
{
    lumalink::render::SparkleOverlay fineTickEffect{};
    lumalink::render::SparkleOverlay coarseTickEffect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::ChurnRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(10.0f))},
        {lumalink::render::effects_helper::DensityParameterId, makeFloatValue(0.5f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeBlack.data())},
        {lumalink::render::effects_helper::BackgroundLevelParameterId, makeFloatValue(0.0f)},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    fineTickEffect.setParameters(parameters, parameterContext);
    coarseTickEffect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{});
    PixelSurface fastSurface(6);
    PixelSurface coarseSurface(6);
    fillSurface(fastSurface, lw::Color{9000, 0, 0, 0, 0});
    fillSurface(coarseSurface, lw::Color{9000, 0, 0, 0, 0});

    (void)fineTickEffect.render(fastSurface.view(), palette, makeTimingContext(40U, 40U, 1U));
    (void)coarseTickEffect.render(coarseSurface.view(), palette, makeTimingContext(200U, 8U, 5U));

    for (size_t index = 0; index < fastSurface.pixels().size(); ++index)
    {
        TEST_ASSERT_TRUE(fastSurface.pixels()[index] == coarseSurface.pixels()[index]);
    }
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_sparkle_overlay_with_zero_density_outputs_scaled_background_only);
    RUN_TEST(test_sparkle_overlay_with_full_density_preserves_foreground);
    RUN_TEST(test_sparkle_overlay_with_zero_spawn_rate_disables_spark_generation);
    RUN_TEST(test_sparkle_overlay_uses_bucketed_deterministic_mask);
    RUN_TEST(test_sparkle_overlay_matches_equal_tick_position_across_different_tick_quanta);
    return UNITY_END();
}

int run_test_a4_sparkle_overlay()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
