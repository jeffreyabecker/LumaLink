#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <algorithm>
#include <span>
#include <vector>

#include "ColorTypes.h"
#include "render/EffectTimingContext.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "modules/effects_core/FlickerOverlay.h"
#include "render/PaletteDefinitions.h"
#include "TestPaletteFactories.h"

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

void fillSurface(PixelSurface& surface, const PicoLED::Color& color)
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

    const uint16_t densityThreshold = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(density);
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
                                 PicoLED::Render::FlickerOverlay::SyncTypeCode);
    const uint16_t first = static_cast<uint16_t>(seed >> 16U);
    const uint16_t second = static_cast<uint16_t>(hash32(seed ^ 0xA5A5A5A5u) >> 16U);
    const uint16_t biased = PicoLED::Render::EffectsHelper::scaleUnitU16(first, second);
    return PicoLED::Render::EffectsHelper::scaleUnitU16(maxBlend, biased);
}

uint16_t computeChaseStep(const uint16_t currentLevel, const uint16_t targetLevel, const uint32_t cycleTicks)
{
    if (currentLevel == targetLevel)
    {
        return 0U;
    }

    const uint32_t distance = currentLevel < targetLevel ? static_cast<uint32_t>(targetLevel - currentLevel)
                                                         : static_cast<uint32_t>(currentLevel - targetLevel);
    return static_cast<uint16_t>(std::max<uint32_t>(1U, (distance + cycleTicks - 1U) / cycleTicks));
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
    uint32_t residualMs = 0U;
};

uint32_t computeCycleTicks(const uint32_t cycleTimeMs, const uint32_t frameDelayMs)
{
    if (cycleTimeMs == 0U)
    {
        return 0U;
    }

    return std::max<uint32_t>(1U, (cycleTimeMs + frameDelayMs - 1U) / frameDelayMs);
}

void retargetEnvelope(EnvelopeState& envelope, const std::size_t envelopeIndex, const uint16_t maxBlend,
                      const uint32_t cycleTicks)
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
    envelope.stepSize = computeChaseStep(envelope.currentLevel, envelope.targetLevel, cycleTicks);
}

EnvelopeState makeEnvelopeState(const std::size_t envelopeIndex, const uint16_t maxBlend, const uint32_t frameNumber,
                                const uint32_t cycleTimeMs, const uint32_t frameDelayMs)
{
    EnvelopeState envelope{};
    if (cycleTimeMs == 0U)
    {
        envelope.currentLevel = computeEnvelopeTargetLevel(envelopeIndex, 0U, maxBlend);
        envelope.targetLevel = envelope.currentLevel;
        return envelope;
    }

    const uint32_t cycleTicks = computeCycleTicks(cycleTimeMs, frameDelayMs);
    const uint32_t timeOffset =
        hash32(static_cast<uint32_t>(envelopeIndex) ^ PicoLED::Render::FlickerOverlay::SyncTypeCode) % cycleTimeMs;
    const uint32_t adjustedFrameNumber = frameNumber + timeOffset;
    const uint32_t segmentIndex = adjustedFrameNumber / cycleTimeMs;
    const uint32_t elapsedWithinSegment = adjustedFrameNumber % cycleTimeMs;
    const uint16_t startLevel = computeEnvelopeTargetLevel(envelopeIndex, segmentIndex, maxBlend);
    const uint16_t targetLevel = computeEnvelopeTargetLevel(envelopeIndex, segmentIndex + 1U, maxBlend);
    const uint16_t segmentProgress = PicoLED::Render::EffectsHelper::scaleRatioToU16(elapsedWithinSegment, cycleTimeMs);

    envelope.currentLevel =
        PicoLED::Render::EffectsHelper::interpolateUnitU16(startLevel, targetLevel, segmentProgress);
    envelope.targetLevel = targetLevel;
    envelope.targetSequenceIndex = segmentIndex + 2U;
    envelope.residualMs = elapsedWithinSegment % frameDelayMs;

    const uint32_t elapsedTicks = std::min<uint32_t>(cycleTicks, elapsedWithinSegment / frameDelayMs);
    const uint32_t remainingTicks = std::max<uint32_t>(1U, cycleTicks > elapsedTicks ? cycleTicks - elapsedTicks : 1U);
    envelope.stepSize = computeChaseStep(envelope.currentLevel, envelope.targetLevel, remainingTicks);
    return envelope;
}

void advanceEnvelope(EnvelopeState& envelope, const std::size_t envelopeIndex, const uint32_t elapsedMs,
                     const uint16_t maxBlend, const uint32_t cycleTimeMs, const uint32_t frameDelayMs)
{
    if (cycleTimeMs == 0U)
    {
        return;
    }

    const uint32_t cycleTicks = computeCycleTicks(cycleTimeMs, frameDelayMs);
    envelope.residualMs += elapsedMs;
    while (envelope.residualMs >= frameDelayMs)
    {
        envelope.residualMs -= frameDelayMs;
        if (envelope.currentLevel == envelope.targetLevel)
        {
            retargetEnvelope(envelope, envelopeIndex, maxBlend, cycleTicks);
        }

        envelope.currentLevel =
            advanceLevelTowardTarget(envelope.currentLevel, envelope.targetLevel, envelope.stepSize);
        if (envelope.currentLevel == envelope.targetLevel)
        {
            retargetEnvelope(envelope, envelopeIndex, maxBlend, cycleTicks);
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
    const uint16_t fraction = PicoLED::Render::EffectsHelper::scaleRatioToU16(remainder, denominator);
    return PicoLED::Render::EffectsHelper::interpolateUnitU16(envelopes[leftIndex].currentLevel,
                                                              envelopes[leftIndex + 1U].currentLevel, fraction);
}

PicoLED::Color blendColor(const PicoLED::Color& foreground, const PicoLED::Color& background, const uint16_t progress)
{
    return PicoLED::Color{
        PicoLED::Render::EffectsHelper::interpolateUnitU16(foreground['R'], background['R'], progress),
        PicoLED::Render::EffectsHelper::interpolateUnitU16(foreground['G'], background['G'], progress),
        PicoLED::Render::EffectsHelper::interpolateUnitU16(foreground['B'], background['B'], progress),
        PicoLED::Render::EffectsHelper::interpolateUnitU16(foreground['C'], background['C'], progress),
        PicoLED::Render::EffectsHelper::interpolateUnitU16(foreground['W'], background['W'], progress),
    };
}

} // namespace

void test_flicker_overlay_with_zero_density_preserves_foreground()
{
    PicoLED::Render::FlickerOverlay effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleRateParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::FlickerDepthParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::DensityParameterId, makeFloatValue(0.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeWhite.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface surface(3);
    fillSurface(surface, PicoLED::Color{6000, 1000, 500, 0, 0});

    (void)effect.render(surface.view(), palette, PicoLED::Render::EffectTimingContext{.renderSequence = 0});

    const PicoLED::Color expected{6000, 1000, 500, 0, 0};

    for (const PicoLED::Color& pixel : surface.pixels())
    {
        TEST_ASSERT_TRUE(pixel == expected);
    }
}

void test_flicker_overlay_with_zero_cycle_time_freezes_deterministic_envelope_state()
{
    PicoLED::Render::FlickerOverlay effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleRateParameterId, makeIntValue(0)},
        {PicoLED::Render::EffectsHelper::FlickerDepthParameterId, makeFloatValue(0.75f)},
        {PicoLED::Render::EffectsHelper::DensityParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeBlack.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette = PicoLED::Test::makeSolidPalette(PicoLED::Color{});
    PixelSurface surface(4);
    fillSurface(surface, PicoLED::Color{8000, 2000, 1000, 0, 0});

    (void)effect.render(surface.view(), palette, PicoLED::Render::EffectTimingContext{.renderSequence = 0});

    const std::size_t envelopeCount = computeEnvelopeCount(surface.pixels().size(), 0.5f);
    const uint16_t maxBlend = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.75f);
    std::vector<EnvelopeState> envelopes(envelopeCount);

    for (size_t index = 0; index < envelopeCount; ++index)
    {
        envelopes[index] = makeEnvelopeState(index, maxBlend, 0U, 0U, 16U);
    }

    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        const uint16_t blendLevel = computePixelBlendLevel(index, surface.pixels().size(), envelopes);
        const PicoLED::Color expected =
            blendColor(PicoLED::Color{8000, 2000, 1000, 0, 0}, PicoLED::Color{}, blendLevel);
        TEST_ASSERT_TRUE(surface.pixels()[index] == expected);
    }
}

void test_flicker_overlay_advances_target_chasing_envelopes_over_time()
{
    PicoLED::Render::FlickerOverlay effect(16);
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> parameters = {
        {PicoLED::Render::EffectsHelper::CycleRateParameterId, makeIntValue(64)},
        {PicoLED::Render::EffectsHelper::FlickerDepthParameterId, makeFloatValue(0.5f)},
        {PicoLED::Render::EffectsHelper::DensityParameterId, makeFloatValue(1.0f)},
        {PicoLED::Render::EffectsHelper::BackgroundModeParameterId,
         makeEnumValue(PicoLED::Render::EffectsHelper::BackgroundModeFill.data())},
    };
    effect.setParameters(parameters);

    PicoLED::RuntimePalette palette =
        PicoLED::RuntimePalette::parse(PicoLED::makeFullRangeStopPaletteSource("000000", "00FF00").c_str());
    PixelSurface surface(2);
    fillSurface(surface, PicoLED::Color{6000, 0, 0, 0, 0});

    const uint32_t frameDelayMs = 16U;
    const uint32_t cycleTimeMs = 64U;
    (void)effect.render(surface.view(), palette, PicoLED::Render::EffectTimingContext{.renderSequence = 0});
    fillSurface(surface, PicoLED::Color{6000, 0, 0, 0, 0});
    (void)effect.render(surface.view(), palette,
                        PicoLED::Render::EffectTimingContext{.renderSequence = 1, .elapsedMs = frameDelayMs});

    const std::size_t envelopeCount = computeEnvelopeCount(surface.pixels().size(), 1.0f);
    const uint16_t maxBlend = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.5f);
    std::vector<EnvelopeState> envelopes(envelopeCount);

    for (size_t index = 0; index < envelopeCount; ++index)
    {
        envelopes[index] = makeEnvelopeState(index, maxBlend, 0U, cycleTimeMs, frameDelayMs);
        advanceEnvelope(envelopes[index], index, frameDelayMs, maxBlend, cycleTimeMs, frameDelayMs);
    }

    for (size_t index = 0; index < surface.pixels().size(); ++index)
    {
        const uint16_t blendLevel = computePixelBlendLevel(index, surface.pixels().size(), envelopes);
        const PicoLED::Color background =
            lw::colors::palettes::samplePaletteAt<PicoLED::Color>(palette.stops(), index, {});
        const PicoLED::Color expected = blendColor(PicoLED::Color{6000, 0, 0, 0, 0}, background, blendLevel);
        TEST_ASSERT_TRUE(surface.pixels()[index] == expected);
    }
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_flicker_overlay_with_zero_density_preserves_foreground);
    RUN_TEST(test_flicker_overlay_with_zero_cycle_time_freezes_deterministic_envelope_state);
    RUN_TEST(test_flicker_overlay_advances_target_chasing_envelopes_over_time);
    return UNITY_END();
}

int run_test_a4_flicker_overlay()
{
    return PicoLED::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}