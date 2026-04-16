#pragma once

#include <LumaLinkJson.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <tuple>
#include <vector>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/BackgroundMode.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"
#include "modules/effects_core/firmware/effects/TypedEffect.h"

namespace lumalink::render
{

struct FlickerOverlaySettingsPublic
{
    float cycleDurationSeconds = 1.0f;
    float flickerDepth = 22937.0f / 65535.0f;
    float density = 16384.0f / 65535.0f;
    effects_helper::BackgroundMode backgroundMode = effects_helper::BackgroundMode::Black;
    uint32_t paletteStep = effects_helper::DefaultPaletteStep;
};

struct FlickerOverlaySettingsNormalized
{
    effects_helper::rendering_rate_t cycleRate = effects_helper::rateFromCycleDurationSeconds(1.0f);
    uint16_t flickerDepth = 22937U;
    uint16_t density = 16384U;
    effects_helper::BackgroundMode backgroundMode = effects_helper::BackgroundMode::Black;
    uint32_t paletteStep = effects_helper::DefaultPaletteStep;
};

using FlickerOverlaySettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"cycleDurationSeconds", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"flickerDepth", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"density", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"backgroundMode", effects_helper::BackgroundModeSpec>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using FlickerOverlaySettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::rate_from_cycle_duration_seconds,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::passthrough<effects_helper::BackgroundMode>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

using FlickerOverlayBase = TypedEffect<FlickerOverlaySettingsPublic, FlickerOverlaySettingsPublicSpec,
                                       FlickerOverlaySettingsNormalized, FlickerOverlaySettingsNormalizationSpec>;

class FlickerOverlay : public FlickerOverlayBase
{
  public:
    using FlickerOverlayBase::setParameters;

    static constexpr uint32_t SyncTypeCode = 0x464C4B4Fu;
    static constexpr float DefaultCycleDurationSeconds = 1.0f;
    static constexpr uint16_t DefaultFlickerDepth = 22937U;
    static constexpr uint16_t DefaultDensity = 16384U;

    FlickerOverlay() = default;

    uint32_t typeCode() const override { return SyncTypeCode; }

    void resetRuntimeState() override
    {
        BaseEffect::resetRuntimeState();
        envelopes_.clear();
        stateDirty_ = true;
    }

    void syncTo(BaseEffect& target) const override
    {
        if (this == &target || typeCode() != target.typeCode())
        {
            return;
        }

        BaseEffect::syncTo(target);

        FlickerOverlay& typedTarget = static_cast<FlickerOverlay&>(target);
        typedTarget.settings_ = settings_;
        typedTarget.settingsPublic_ = settingsPublic_;
        typedTarget.envelopes_ = envelopes_;
        typedTarget.stateDirty_ = stateDirty_;
    }

  protected:
    void onSettingsChanged(const FlickerOverlaySettingsNormalized& previousSettings,
                           const FlickerOverlaySettingsNormalized& currentSettings) override
    {
        stateDirty_ = stateDirty_ || previousSettings.cycleRate != currentSettings.cycleRate ||
                      previousSettings.flickerDepth != currentSettings.flickerDepth ||
                      previousSettings.density != currentSettings.density;
    }

    void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                      const EffectRenderingContext& timingContext) override
    {
        if (pixels.size() == 0U)
        {
            return;
        }

        palette.update(settings_.paletteStep);

        const uint16_t maxBlend = settings_.flickerDepth;
        const std::size_t envelopeCount = computeEnvelopeCount(pixels.size(), settings_.density);
        if (maxBlend == 0U || envelopeCount == 0U)
        {
            return;
        }

        const auto options = makeSamplingOptions();
        const effects_helper::BackgroundColorSampler backgroundSampler(palette, settings_.backgroundMode, options);
        ensureEnvelopeState(envelopeCount, maxBlend, timingContext);
        advanceEnvelopeState(timingContext, maxBlend);

        for (std::size_t index = 0; index < pixels.size(); ++index)
        {
            const uint16_t blendLevel = computePixelBlendLevel(index, pixels.size());
            if (blendLevel == 0U)
            {
                continue;
            }

            pixels[index] = blendColor(pixels[index], backgroundSampler(index), blendLevel);
        }
    }

  private:
    struct EnvelopeState
    {
        uint16_t currentLevel = 0U;
        uint16_t targetLevel = 0U;
        uint16_t stepSize = 0U;
        uint32_t targetSequenceIndex = 1U;
    };

    static lw::colors::palettes::PaletteSampleOptions<lw::Color> makeSamplingOptions()
    {
        return effects_helper::makeDefaultSampleOptions();
    }

    static std::size_t computeEnvelopeCount(std::size_t pixelCount, uint16_t density)
    {
        if (pixelCount == 0U || density == 0U)
        {
            return 0U;
        }

        const uint32_t scaled = static_cast<uint32_t>(pixelCount) * static_cast<uint32_t>(density) + 32767U;
        const std::size_t count = static_cast<std::size_t>(scaled / 65535U);
        return std::clamp<std::size_t>(count == 0U ? 1U : count, 1U, pixelCount);
    }

    static uint32_t hash32(uint32_t value)
    {
        value += 0x9E3779B9u;
        value = (value ^ (value >> 16U)) * 0x85EBCA6Bu;
        value = (value ^ (value >> 13U)) * 0xC2B2AE35u;
        return value ^ (value >> 16U);
    }

    static uint16_t computeEnvelopeTargetLevel(std::size_t envelopeIndex, uint32_t segmentIndex, uint16_t maxBlend)
    {
        const uint32_t seed =
            hash32(static_cast<uint32_t>(envelopeIndex) * 0x27D4EB2Du ^ (segmentIndex * 0x165667B1u) ^ SyncTypeCode);
        const uint16_t first = static_cast<uint16_t>(seed >> 16U);
        const uint16_t second = static_cast<uint16_t>(hash32(seed ^ 0xA5A5A5A5u) >> 16U);
        const uint16_t biased = effects_helper::scaleUnitU16(first, second);
        return effects_helper::scaleUnitU16(maxBlend, biased);
    }

    static uint16_t computeChaseStep(uint16_t currentLevel, uint16_t targetLevel, uint32_t durationTicks)
    {
        if (currentLevel == targetLevel)
        {
            return 0U;
        }

        const uint32_t distance = currentLevel < targetLevel ? static_cast<uint32_t>(targetLevel - currentLevel)
                                                             : static_cast<uint32_t>(currentLevel - targetLevel);
        const uint32_t duration = std::max<uint32_t>(1U, durationTicks);
        return static_cast<uint16_t>(std::max<uint32_t>(1U, (distance + duration - 1U) / duration));
    }

    static uint16_t advanceLevelTowardTarget(uint16_t currentLevel, uint16_t targetLevel, uint32_t stepAmount)
    {
        if (currentLevel == targetLevel || stepAmount == 0U)
        {
            return currentLevel;
        }

        if (currentLevel < targetLevel)
        {
            const uint32_t advanced = static_cast<uint32_t>(currentLevel) + stepAmount;
            return static_cast<uint16_t>(std::min<uint32_t>(targetLevel, advanced));
        }

        return static_cast<uint16_t>(currentLevel -
                                     std::min<uint32_t>(stepAmount, static_cast<uint32_t>(currentLevel - targetLevel)));
    }

    void retargetEnvelope(EnvelopeState& envelope, std::size_t envelopeIndex, uint16_t maxBlend)
    {
        if (settings_.cycleRate == 0)
        {
            envelope.targetLevel = envelope.currentLevel;
            envelope.stepSize = 0U;
            return;
        }

        uint16_t nextTarget = envelope.currentLevel;
        uint32_t nextSequenceIndex = envelope.targetSequenceIndex;
        for (uint8_t attempt = 0U; attempt < 3U && nextTarget == envelope.currentLevel; ++attempt)
        {
            nextTarget = computeEnvelopeTargetLevel(envelopeIndex, nextSequenceIndex, maxBlend);
            ++nextSequenceIndex;
        }

        envelope.targetLevel = nextTarget;
        envelope.targetSequenceIndex = nextSequenceIndex;

        uint32_t wholeRate = static_cast<uint32_t>(settings_.cycleRate.wholeUnitsMagnitude());
        if (wholeRate == 0U)
        {
            wholeRate = 1U;
        }
        const uint32_t cycleDuration = 65536U / wholeRate;
        envelope.stepSize =
            computeChaseStep(envelope.currentLevel, envelope.targetLevel, std::max<uint32_t>(1U, cycleDuration));
    }

    EnvelopeState makeEnvelopeState(std::size_t envelopeIndex, uint16_t maxBlend,
                                    const EffectRenderingContext& timingContext) const
    {
        EnvelopeState envelope{};
        if (settings_.cycleRate == 0)
        {
            envelope.currentLevel = computeEnvelopeTargetLevel(envelopeIndex, 0U, maxBlend);
            envelope.targetLevel = envelope.currentLevel;
            envelope.stepSize = 0U;
            envelope.targetSequenceIndex = 1U;
            return envelope;
        }

        uint32_t wholeRate = static_cast<uint32_t>(settings_.cycleRate.wholeUnitsMagnitude());
        if (wholeRate == 0U)
        {
            wholeRate = 1U;
        }

        const uint32_t phaseShift = hash32(static_cast<uint32_t>(envelopeIndex) ^ SyncTypeCode) & 0xFFFFu;
        const uint32_t rawPhase = static_cast<uint32_t>(timingContext.tickIndex) * wholeRate + phaseShift;
        const uint32_t segmentIndex = rawPhase >> 16u;
        const uint16_t elapsedU16 = static_cast<uint16_t>(rawPhase);

        const uint16_t startLevel = computeEnvelopeTargetLevel(envelopeIndex, segmentIndex, maxBlend);
        const uint16_t activeTargetLevel = computeEnvelopeTargetLevel(envelopeIndex, segmentIndex + 1U, maxBlend);

        envelope.currentLevel = effects_helper::interpolateUnitU16(startLevel, activeTargetLevel, elapsedU16);
        envelope.targetLevel = activeTargetLevel;
        envelope.targetSequenceIndex = segmentIndex + 2U;

        const uint32_t remainingU16 = 65536U - static_cast<uint32_t>(elapsedU16);
        const uint32_t remainingDuration = std::max<uint32_t>(1U, remainingU16 / wholeRate);
        envelope.stepSize = computeChaseStep(envelope.currentLevel, envelope.targetLevel, remainingDuration);
        return envelope;
    }

    void ensureEnvelopeState(std::size_t envelopeCount, uint16_t maxBlend,
                             const EffectRenderingContext& timingContext)
    {
        if (!stateDirty_ && envelopes_.size() == envelopeCount)
        {
            return;
        }

        envelopes_.resize(envelopeCount);
        for (std::size_t index = 0; index < envelopeCount; ++index)
        {
            envelopes_[index] = makeEnvelopeState(index, maxBlend, timingContext);
        }

        stateDirty_ = false;
    }

    void stepEnvelope(EnvelopeState& envelope, std::size_t envelopeIndex, uint16_t maxBlend, uint32_t elapsedTicks)
    {
        uint32_t remainingElapsedTicks = elapsedTicks;
        while (remainingElapsedTicks > 0U)
        {
            if (envelope.currentLevel == envelope.targetLevel)
            {
                retargetEnvelope(envelope, envelopeIndex, maxBlend);
            }

            if (envelope.currentLevel == envelope.targetLevel || envelope.stepSize == 0U)
            {
                return;
            }

            const uint32_t distance = envelope.currentLevel < envelope.targetLevel
                                          ? static_cast<uint32_t>(envelope.targetLevel - envelope.currentLevel)
                                          : static_cast<uint32_t>(envelope.currentLevel - envelope.targetLevel);
            const uint32_t ticksToTarget =
                std::max<uint32_t>(1U, (distance + envelope.stepSize - 1U) / envelope.stepSize);
            const uint32_t stepDurationTicks = std::min(remainingElapsedTicks, ticksToTarget);
            const uint64_t stepAmountRaw = static_cast<uint64_t>(envelope.stepSize) * stepDurationTicks;
            const uint32_t stepAmount =
                stepAmountRaw > static_cast<uint64_t>(UINT32_MAX) ? UINT32_MAX : static_cast<uint32_t>(stepAmountRaw);

            envelope.currentLevel = advanceLevelTowardTarget(envelope.currentLevel, envelope.targetLevel, stepAmount);
            remainingElapsedTicks -= stepDurationTicks;

            if (envelope.currentLevel == envelope.targetLevel)
            {
                retargetEnvelope(envelope, envelopeIndex, maxBlend);
            }
        }
    }

    void advanceEnvelopeState(const EffectRenderingContext& timingContext, uint16_t maxBlend)
    {
        if (settings_.cycleRate == 0 || envelopes_.empty())
        {
            return;
        }

        const uint32_t elapsedTicks = timingContext.tickDelta;
        if (elapsedTicks == 0U)
        {
            return;
        }

        for (std::size_t index = 0; index < envelopes_.size(); ++index)
        {
            stepEnvelope(envelopes_[index], index, maxBlend, elapsedTicks);
        }
    }

    uint16_t computePixelBlendLevel(std::size_t pixelIndex, std::size_t pixelCount) const
    {
        if (envelopes_.empty())
        {
            return 0U;
        }

        if (envelopes_.size() == 1U || pixelCount <= 1U)
        {
            return envelopes_.front().currentLevel;
        }

        const uint32_t numerator = static_cast<uint32_t>(pixelIndex) * static_cast<uint32_t>(envelopes_.size() - 1U);
        const uint32_t denominator = static_cast<uint32_t>(pixelCount - 1U);
        const std::size_t leftIndex =
            std::min<std::size_t>(static_cast<std::size_t>(numerator / denominator), envelopes_.size() - 1U);

        if (leftIndex >= envelopes_.size() - 1U)
        {
            return envelopes_.back().currentLevel;
        }

        const uint32_t remainder = numerator % denominator;
        const uint16_t fraction = effects_helper::scaleRatioToU16(remainder, denominator);
        return effects_helper::interpolateUnitU16(
            envelopes_[leftIndex].currentLevel, envelopes_[leftIndex + 1U].currentLevel, fraction);
    }

    static lw::Color blendColor(const lw::Color& foreground, const lw::Color& background, uint16_t progress)
    {
        return lw::Color{
            effects_helper::interpolateUnitU16(foreground['R'], background['R'], progress),
            effects_helper::interpolateUnitU16(foreground['G'], background['G'], progress),
            effects_helper::interpolateUnitU16(foreground['B'], background['B'], progress),
            effects_helper::interpolateUnitU16(foreground['C'], background['C'], progress),
            effects_helper::interpolateUnitU16(foreground['W'], background['W'], progress),
        };
    }

    std::vector<EnvelopeState> envelopes_{};
    bool stateDirty_ = true;
};

} // namespace lumalink::render
