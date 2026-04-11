#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <algorithm>
#include <span>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "render/EffectParameters.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/FlickerOverlay.h"
#include "kernel/PaletteCatalogStore.h"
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

std::size_t computeEnvelopeCount(const std::size_t pixelCount, const float density)
{
    if (pixelCount == 0U)
    {
        return 0U;
    }

    const uint16_t densityThreshold = lumalink::render::effects_helper::sanitizeUnitIntervalU16(density);
    if (densityThreshold == 0U)
    {
        return 0U;
    }

    const uint32_t scaled = static_cast<uint32_t>(pixelCount) * static_cast<uint32_t>(densityThreshold) + 32767U;
    const std::size_t count = static_cast<std::size_t>(scaled / 65535U);
    return std::clamp<std::size_t>(count == 0U ? 1U : count, 1U, pixelCount);
}

uint16_t computeEnvelopeTargetLevel(const std::size_t envelopeIndex, const uint32_t segmentIndex,
                                    const uint16_t maxBlend)
{
    const uint32_t seed = hash32(static_cast<uint32_t>(envelopeIndex) * 0x27D4EB2Du ^ (segmentIndex * 0x165667B1u) ^
                                 lumalink::render::FlickerOverlay::SyncTypeCode);
    const uint16_t first = static_cast<uint16_t>(seed >> 16U);
    const uint16_t second = static_cast<uint16_t>(hash32(seed ^ 0xA5A5A5A5u) >> 16U);
    const uint16_t biased = lumalink::render::effects_helper::scaleUnitU16(first, second);
    return lumalink::render::effects_helper::scaleUnitU16(maxBlend, biased);
}

uint16_t computeChaseStep(const uint16_t currentLevel, const uint16_t targetLevel, const uint32_t durationTicks)
{
    if (currentLevel == targetLevel)
    {
        return 0U;
    }

    const uint32_t distance = currentLevel < targetLevel ? static_cast<uint32_t>(targetLevel - currentLevel)
                                                         : static_cast<uint32_t>(currentLevel - targetLevel);
    return static_cast<uint16_t>(std::max<uint32_t>(1U, (distance + durationTicks - 1U) / durationTicks));
}

uint16_t advanceLevelTowardTarget(const uint16_t currentLevel, const uint16_t targetLevel, const uint16_t stepSize)
{
    if (currentLevel == targetLevel || stepSize == 0U)
    {
        return currentLevel;
    }

    if (currentLevel < targetLevel)
    {
        return static_cast<uint16_t>(std::min<uint32_t>(targetLevel, static_cast<uint32_t>(currentLevel) + stepSize));
    }

    return static_cast<uint16_t>(currentLevel - std::min<uint16_t>(stepSize, currentLevel - targetLevel));
}

struct EnvelopeState
{
    uint16_t currentLevel = 0U;
    uint16_t targetLevel = 0U;
    uint16_t stepSize = 0U;
    uint32_t targetSequenceIndex = 1U;
};

void retargetEnvelope(EnvelopeState& envelope, const std::size_t envelopeIndex, const uint16_t maxBlend,
                      const uint32_t cycleRate)
{
    uint16_t nextTarget = envelope.currentLevel;
    uint32_t nextSequenceIndex = envelope.targetSequenceIndex;
    for (uint8_t attempt = 0U; attempt < 3U && nextTarget == envelope.currentLevel; ++attempt)
    {
        nextTarget = computeEnvelopeTargetLevel(envelopeIndex, nextSequenceIndex, maxBlend);
        ++nextSequenceIndex;
    }

    envelope.targetLevel = nextTarget;
    envelope.targetSequenceIndex = nextSequenceIndex;
    const uint32_t cycleDuration = cycleRate > 0U ? 65536U / cycleRate : 0U;
    envelope.stepSize =
        computeChaseStep(envelope.currentLevel, envelope.targetLevel, std::max<uint32_t>(1U, cycleDuration));
}

lumalink::render::EffectRenderingContext makeTimingContext(const uint32_t positionUnits,
                                                          const uint32_t renderSequence = 0U,
                                                          const uint32_t tickQuantum = 1U,
                                                          const uint32_t tickDelta = 0U)
{
    const uint32_t quantum = tickQuantum == 0U ? 1U : tickQuantum;
    return lumalink::render::EffectRenderingContext{
        .renderSequence = renderSequence,
        .tickIndex = positionUnits / quantum,
        .tickDelta = tickDelta,
    };
}

EnvelopeState makeEnvelopeState(const std::size_t envelopeIndex, const uint16_t maxBlend, const uint32_t tickPosition,
                                const uint32_t cycleRate)
{
    EnvelopeState envelope{};
    if (cycleRate == 0U)
    {
        envelope.currentLevel = computeEnvelopeTargetLevel(envelopeIndex, 0U, maxBlend);
        envelope.targetLevel = envelope.currentLevel;
        return envelope;
    }

    // Desynchronise envelopes by adding a per-envelope U16 phase shift.
    const uint32_t phaseShift =
        hash32(static_cast<uint32_t>(envelopeIndex) ^ lumalink::render::FlickerOverlay::SyncTypeCode) & 0xFFFFu;
    const uint32_t rawPhase = tickPosition * cycleRate + phaseShift;
    const uint32_t segmentIndex = rawPhase >> 16u;
    const uint16_t elapsedU16 = static_cast<uint16_t>(rawPhase);

    const uint16_t startLevel = computeEnvelopeTargetLevel(envelopeIndex, segmentIndex, maxBlend);
    const uint16_t targetLevel = computeEnvelopeTargetLevel(envelopeIndex, segmentIndex + 1U, maxBlend);

    envelope.currentLevel = lumalink::render::effects_helper::interpolateUnitU16(startLevel, targetLevel, elapsedU16);
    envelope.targetLevel = targetLevel;
    envelope.targetSequenceIndex = segmentIndex + 2U;
    const uint32_t remainingU16 = 65536U - static_cast<uint32_t>(elapsedU16);
    const uint32_t remainingDuration = std::max<uint32_t>(1U, remainingU16 / std::max<uint32_t>(1U, cycleRate));
    envelope.stepSize = computeChaseStep(envelope.currentLevel, envelope.targetLevel, remainingDuration);
    return envelope;
}

void advanceEnvelope(EnvelopeState& envelope, const std::size_t envelopeIndex, const uint32_t elapsedTicks,
                     const uint16_t maxBlend, const uint32_t cycleRate)
{
    if (cycleRate == 0U)
    {
        return;
    }

    uint32_t remainingElapsedTicks = elapsedTicks;
    while (remainingElapsedTicks > 0U)
    {
        if (envelope.currentLevel == envelope.targetLevel)
        {
            retargetEnvelope(envelope, envelopeIndex, maxBlend, cycleRate);
        }

        if (envelope.currentLevel == envelope.targetLevel || envelope.stepSize == 0U)
        {
            return;
        }

        const uint32_t distance = envelope.currentLevel < envelope.targetLevel
                                      ? static_cast<uint32_t>(envelope.targetLevel - envelope.currentLevel)
                                      : static_cast<uint32_t>(envelope.currentLevel - envelope.targetLevel);
        const uint32_t ticksToTarget = std::max<uint32_t>(1U, (distance + envelope.stepSize - 1U) / envelope.stepSize);
        const uint32_t stepDurationTicks = std::min(remainingElapsedTicks, ticksToTarget);
        const uint64_t stepAmountRaw = static_cast<uint64_t>(envelope.stepSize) * stepDurationTicks;
        const uint32_t stepAmount =
            stepAmountRaw > static_cast<uint64_t>(UINT32_MAX) ? UINT32_MAX : static_cast<uint32_t>(stepAmountRaw);

        envelope.currentLevel = advanceLevelTowardTarget(envelope.currentLevel, envelope.targetLevel, stepAmount);
        remainingElapsedTicks -= stepDurationTicks;

        if (envelope.currentLevel == envelope.targetLevel)
        {
            retargetEnvelope(envelope, envelopeIndex, maxBlend, cycleRate);
        }
    }
}

uint16_t computePixelBlendLevel(const std::size_t pixelIndex, const std::size_t pixelCount,
                                const std::vector<EnvelopeState>& envelopes)
{
    if (envelopes.empty())
    {
        return 0U;
    }

    if (envelopes.size() == 1U || pixelCount <= 1U)
    {
        return envelopes.front().currentLevel;
    }

    const uint32_t numerator = static_cast<uint32_t>(pixelIndex) * static_cast<uint32_t>(envelopes.size() - 1U);
    const uint32_t denominator = static_cast<uint32_t>(pixelCount - 1U);
    const std::size_t leftIndex =
        std::min<std::size_t>(static_cast<std::size_t>(numerator / denominator), envelopes.size() - 1U);

    if (leftIndex >= envelopes.size() - 1U)
    {
        return envelopes.back().currentLevel;
    }

    const uint32_t remainder = numerator % denominator;
    const uint16_t fraction = lumalink::render::effects_helper::scaleRatioToU16(remainder, denominator);
    return lumalink::render::effects_helper::interpolateUnitU16(envelopes[leftIndex].currentLevel,
                                                              envelopes[leftIndex + 1U].currentLevel, fraction);
}

lw::Color blendColor(const lw::Color& foreground, const lw::Color& background, const uint16_t progress)
{
    return lw::Color{
        lumalink::render::effects_helper::interpolateUnitU16(foreground['R'], background['R'], progress),
        lumalink::render::effects_helper::interpolateUnitU16(foreground['G'], background['G'], progress),
        lumalink::render::effects_helper::interpolateUnitU16(foreground['B'], background['B'], progress),
        lumalink::render::effects_helper::interpolateUnitU16(foreground['C'], background['C'], progress),
        lumalink::render::effects_helper::interpolateUnitU16(foreground['W'], background['W'], progress),
    };
}

} // namespace

void test_flicker_overlay_with_zero_density_preserves_foreground()
{
    lumalink::render::FlickerOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::CycleRateParameterId, makeIntValue(0)},
        {lumalink::render::effects_helper::FlickerDepthParameterId, makeFloatValue(1.0f)},
        {lumalink::render::effects_helper::DensityParameterId, makeFloatValue(0.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeWhite.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{});
    PixelSurface surface(3);
    fillSurface(surface, lw::Color{6000, 1000, 500, 0, 0});

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    const lw::Color expected{6000, 1000, 500, 0, 0};

    for (const lw::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == expected);
    }
}

void test_flicker_overlay_with_zero_cycle_rate_freezes_deterministic_envelope_state()
{
    lumalink::render::FlickerOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::CycleRateParameterId, makeIntValue(0)},
        {lumalink::render::effects_helper::FlickerDepthParameterId, makeFloatValue(0.75f)},
        {lumalink::render::effects_helper::DensityParameterId, makeFloatValue(0.5f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeBlack.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette = lumalink::test::makeSolidPalette(lw::Color{});
    PixelSurface surface(4);
    fillSurface(surface, lw::Color{8000, 2000, 1000, 0, 0});

    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));

    const std::size_t envelopeCount = computeEnvelopeCount(surface.pixels().size(), 0.5f);
    const uint16_t maxBlend = lumalink::render::effects_helper::sanitizeUnitIntervalU16(0.75f);
    std::vector<EnvelopeState> envelopes(envelopeCount);

    for (size_t index = 0; index < envelopeCount; ++index)
    {
        envelopes[index] = makeEnvelopeState(index, maxBlend, 0U, 0U);
    }

    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        const uint16_t blendLevel = computePixelBlendLevel(index, surface.pixels().size(), envelopes);
        const lw::Color expected = blendColor(lw::Color{8000, 2000, 1000, 0, 0}, lw::Color{}, blendLevel);
        TEST_ASSERT_TRUE(surface.pixels()[index] == expected);
    }
}

void test_flicker_overlay_advances_target_chasing_envelopes_over_time()
{
    lumalink::render::FlickerOverlay effect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(64.0f))},
        {lumalink::render::effects_helper::FlickerDepthParameterId, makeFloatValue(0.5f)},
        {lumalink::render::effects_helper::DensityParameterId, makeFloatValue(1.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeFill.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    effect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette =
        lumalink::RuntimePalette::parse(lumalink::makeFullRangeStopPaletteSource("000000", "00FF00").c_str());
    PixelSurface surface(2);
    fillSurface(surface, lw::Color{6000, 0, 0, 0, 0});

    const uint32_t elapsedTicks = 16U;
    const uint32_t cycleRate = 64U;
    (void)effect.render(surface.view(), palette, makeTimingContext(0U, 0U));
    fillSurface(surface, lw::Color{6000, 0, 0, 0, 0});
    (void)effect.render(surface.view(), palette, makeTimingContext(elapsedTicks, 1U, elapsedTicks, elapsedTicks));

    const std::size_t envelopeCount = computeEnvelopeCount(surface.pixels().size(), 1.0f);
    const uint16_t maxBlend = lumalink::render::effects_helper::sanitizeUnitIntervalU16(0.5f);
    std::vector<EnvelopeState> envelopes(envelopeCount);

    for (size_t index = 0; index < envelopeCount; ++index)
    {
        envelopes[index] = makeEnvelopeState(index, maxBlend, 0U, cycleRate);
        advanceEnvelope(envelopes[index], index, elapsedTicks, maxBlend, cycleRate);
    }

    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        const uint16_t blendLevel = computePixelBlendLevel(index, surface.pixels().size(), envelopes);
        const lw::Color background = lw::colors::palettes::samplePaletteAt<lw::Color>(palette.stops(), index, {});
        const lw::Color expected = blendColor(lw::Color{6000, 0, 0, 0, 0}, background, blendLevel);
        TEST_ASSERT_TRUE(surface.pixels()[index] == expected);
    }
}

void test_flicker_overlay_matches_equal_elapsed_ticks_across_different_tick_quanta()
{
    lumalink::render::FlickerOverlay fineTickEffect{};
    lumalink::render::FlickerOverlay coarseTickEffect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(64.0f))},
        {lumalink::render::effects_helper::FlickerDepthParameterId, makeFloatValue(0.5f)},
        {lumalink::render::effects_helper::DensityParameterId, makeFloatValue(1.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeFill.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    fineTickEffect.setParameters(parameters, parameterContext);
    coarseTickEffect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette =
        lumalink::RuntimePalette::parse(lumalink::makeFullRangeStopPaletteSource("000000", "00FF00").c_str());
    PixelSurface fastSurface(2);
    PixelSurface coarseSurface(2);
    fillSurface(fastSurface, lw::Color{6000, 0, 0, 0, 0});
    fillSurface(coarseSurface, lw::Color{6000, 0, 0, 0, 0});

    (void)fineTickEffect.render(fastSurface.view(), palette, makeTimingContext(0U, 0U, 1U));
    (void)coarseTickEffect.render(coarseSurface.view(), palette, makeTimingContext(0U, 0U, 4U));

    fillSurface(fastSurface, lw::Color{6000, 0, 0, 0, 0});
    fillSurface(coarseSurface, lw::Color{6000, 0, 0, 0, 0});
    (void)fineTickEffect.render(fastSurface.view(), palette, makeTimingContext(16U, 16U, 1U, 16U));
    (void)coarseTickEffect.render(coarseSurface.view(), palette, makeTimingContext(16U, 4U, 4U, 16U));

    for (size_t index = 0; index < fastSurface.pixels().size(); ++index)
    {
        TEST_ASSERT_TRUE(fastSurface.pixels()[index] == coarseSurface.pixels()[index]);
    }
}

void test_flicker_overlay_ignores_effect_schedule_hint_for_timing()
{
    lumalink::render::FlickerOverlay fastStepEffect{};
    lumalink::render::FlickerOverlay slowStepEffect{};
    std::vector<std::pair<std::string_view, lumalink::render::EffectParameterValue>> parameters = {
        {lumalink::render::effects_helper::CycleRateParameterId, makeFloatValue(durationSecondsFromLegacyRate(64.0f))},
        {lumalink::render::effects_helper::FlickerDepthParameterId, makeFloatValue(0.5f)},
        {lumalink::render::effects_helper::DensityParameterId, makeFloatValue(1.0f)},
        {lumalink::render::effects_helper::BackgroundModeParameterId,
         makeEnumValue(lumalink::render::effects_helper::BackgroundModeFill.data())},
    };
    lumalink::render::EffectRenderingContext parameterContext{};
    fastStepEffect.setParameters(parameters, parameterContext);
    slowStepEffect.setParameters(parameters, parameterContext);

    lumalink::RuntimePalette palette =
        lumalink::RuntimePalette::parse(lumalink::makeFullRangeStopPaletteSource("000000", "00FF00").c_str());
    PixelSurface fastSurface(2);
    PixelSurface slowSurface(2);
    fillSurface(fastSurface, lw::Color{6000, 0, 0, 0, 0});
    fillSurface(slowSurface, lw::Color{6000, 0, 0, 0, 0});

    (void)fastStepEffect.render(fastSurface.view(), palette, makeTimingContext(0U, 0U, 1U));
    (void)slowStepEffect.render(slowSurface.view(), palette, makeTimingContext(0U, 0U, 1U));

    fillSurface(fastSurface, lw::Color{6000, 0, 0, 0, 0});
    fillSurface(slowSurface, lw::Color{6000, 0, 0, 0, 0});
    (void)fastStepEffect.render(fastSurface.view(), palette, makeTimingContext(16U, 16U, 1U, 16U));
    (void)slowStepEffect.render(slowSurface.view(), palette, makeTimingContext(16U, 16U, 1U, 16U));

    for (size_t index = 0; index < fastSurface.pixels().size(); ++index)
    {
        TEST_ASSERT_TRUE(fastSurface.pixels()[index] == slowSurface.pixels()[index]);
    }
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_flicker_overlay_with_zero_density_preserves_foreground);
    RUN_TEST(test_flicker_overlay_with_zero_cycle_rate_freezes_deterministic_envelope_state);
    RUN_TEST(test_flicker_overlay_advances_target_chasing_envelopes_over_time);
    RUN_TEST(test_flicker_overlay_matches_equal_elapsed_ticks_across_different_tick_quanta);
    RUN_TEST(test_flicker_overlay_ignores_effect_schedule_hint_for_timing);
    return UNITY_END();
}

int run_test_a4_flicker_overlay()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}