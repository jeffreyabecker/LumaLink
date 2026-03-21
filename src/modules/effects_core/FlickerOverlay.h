#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace PicoLED::Render
{

class FlickerOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x464C4B4Fu;
    static constexpr float DefaultCycleDurationSeconds = 1.0f;
    static constexpr uint16_t DefaultFlickerDepth = 22937U;
    static constexpr uint16_t DefaultDensity = 16384U;

    explicit FlickerOverlay() = default;

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const EffectParameterSet& parameters, EffectRenderingContext& context) override
    {
        const ParameterSettings updated = parameterSettingsApplicator_.apply(parameters, context, settings_);
        stateDirty_ = stateDirty_ || updated.cycleRate != settings_.cycleRate ||
                      updated.flickerDepth != settings_.flickerDepth || updated.density != settings_.density;
        settings_ = updated;
    }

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
        typedTarget.envelopes_ = envelopes_;
        typedTarget.stateDirty_ = stateDirty_;
    }

  protected:
    void renderEffect(PixelView& pixels, RuntimePaletteInterface& palette,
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
        const EffectsHelper::BackgroundColorSampler backgroundSampler(palette, settings_.backgroundMode, options);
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
    struct ParameterSettings
    {
        EffectsHelper::rendering_rate_t cycleRate =
            EffectsHelper::rateFromCycleDurationSeconds(DefaultCycleDurationSeconds);
        // Closed unit interval in 0..65535 for maximum blend toward background.
        uint16_t flickerDepth = DefaultFlickerDepth;
        // Closed unit interval in 0..65535 for envelope density across pixels.
        uint16_t density = DefaultDensity;
        EffectsHelper::BackgroundMode backgroundMode = EffectsHelper::BackgroundMode::Black;
        uint32_t paletteStep = EffectsHelper::DefaultPaletteStep;
    };

    struct EnvelopeState
    {
        uint16_t currentLevel = 0U;
        uint16_t targetLevel = 0U;
        uint16_t stepSize = 0U;
        uint32_t targetSequenceIndex = 1U;
    };

    class FlickerOverlayParameterSettingsApplicator : public EffectsHelper::DynamicSettingsApplicator<ParameterSettings>
    {
      public:
        FlickerOverlayParameterSettingsApplicator()
            : EffectsHelper::DynamicSettingsApplicator<ParameterSettings>(makeApplicators())
        {
        }

      private:
        [[nodiscard]] static EffectsHelper::ParameterApplicatorMap<ParameterSettings> makeApplicators()
        {
            return EffectsHelper::ParameterApplicatorBuilder<ParameterSettings>()
                .addCycleDurationValue(EffectsHelper::CycleRateParameterId,
                                       [](ParameterSettings& settings, const EffectsHelper::rendering_rate_t value)
                                       { settings.cycleRate = value; })
                .addUnitIntervalValue(EffectsHelper::FlickerDepthParameterId,
                                      [](ParameterSettings& settings, const uint16_t value)
                                      { settings.flickerDepth = value; })
                .addUnitIntervalValue(EffectsHelper::DensityParameterId,
                                      [](ParameterSettings& settings, const uint16_t value)
                                      { settings.density = value; })
                .addEnumValue(EffectsHelper::BackgroundModeParameterId,
                              std::span<const std::pair<std::string_view, EffectsHelper::BackgroundMode>>(
                                  EffectsHelper::BackgroundModeMapping),
                              EffectsHelper::BackgroundMode::Fill,
                              [](ParameterSettings& settings, const EffectsHelper::BackgroundMode value)
                              { settings.backgroundMode = value; })
                .addParsedValue<uint32_t>(EffectsHelper::PaletteStepParameterId, &EffectsHelper::readPaletteStepValue,
                                          [](ParameterSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<Color> makeSamplingOptions()
    {
        return EffectsHelper::makeDefaultSampleOptions();
    }

    [[nodiscard]] static std::size_t computeEnvelopeCount(const std::size_t pixelCount, const uint16_t density)
    {
        if (pixelCount == 0U)
        {
            return 0U;
        }

        if (density == 0U)
        {
            return 0U;
        }

        const uint32_t scaled = static_cast<uint32_t>(pixelCount) * static_cast<uint32_t>(density) + 32767U;
        const std::size_t count = static_cast<std::size_t>(scaled / 65535U);
        return std::clamp<std::size_t>(count == 0U ? 1U : count, 1U, pixelCount);
    }

    [[nodiscard]] static uint32_t hash32(uint32_t value)
    {
        value += 0x9E3779B9u;
        value = (value ^ (value >> 16U)) * 0x85EBCA6Bu;
        value = (value ^ (value >> 13U)) * 0xC2B2AE35u;
        return value ^ (value >> 16U);
    }

    [[nodiscard]] static uint16_t computeEnvelopeTargetLevel(const std::size_t envelopeIndex,
                                                             const uint32_t segmentIndex, const uint16_t maxBlend)
    {
        const uint32_t seed =
            hash32(static_cast<uint32_t>(envelopeIndex) * 0x27D4EB2Du ^ (segmentIndex * 0x165667B1u) ^ SyncTypeCode);
        const uint16_t first = static_cast<uint16_t>(seed >> 16U);
        const uint16_t second = static_cast<uint16_t>(hash32(seed ^ 0xA5A5A5A5u) >> 16U);
        const uint16_t biased = EffectsHelper::scaleUnitU16(first, second);
        return EffectsHelper::scaleUnitU16(maxBlend, biased);
    }

    [[nodiscard]] static uint16_t computeChaseStep(const uint16_t currentLevel, const uint16_t targetLevel,
                                                   const uint32_t durationTicks)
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

    [[nodiscard]] static uint16_t advanceLevelTowardTarget(const uint16_t currentLevel, const uint16_t targetLevel,
                                                           const uint32_t stepAmount)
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

    void retargetEnvelope(EnvelopeState& envelope, const std::size_t envelopeIndex, const uint16_t maxBlend)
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
        // Convert the internal fixed-point rate to a whole-number rate for cycle-duration math.
        // Duration of one full cycle in ticks: 65536 / wholeRate
        uint32_t wholeRate = static_cast<uint32_t>(EffectsHelper::rateQ5Magnitude(settings_.cycleRate) >>
                                                   EffectsHelper::RateQ5FractionalBits);
        if (wholeRate == 0U)
        {
            wholeRate = 1U;
        }
        const uint32_t cycleDuration = 65536U / wholeRate;
        envelope.stepSize =
            computeChaseStep(envelope.currentLevel, envelope.targetLevel, std::max<uint32_t>(1U, cycleDuration));
    }

    [[nodiscard]] EnvelopeState makeEnvelopeState(const std::size_t envelopeIndex, const uint16_t maxBlend,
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

        // Desynchronise envelopes by adding a per-envelope U16 phase shift.
        // Convert the internal fixed-point rate to a whole-number rate for the bespoke phase tracking.
        // Sub-1 rates floor to zero whole rate and are treated as frozen.
        uint32_t wholeRate = static_cast<uint32_t>(EffectsHelper::rateQ5Magnitude(settings_.cycleRate) >>
                                                   EffectsHelper::RateQ5FractionalBits);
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

        envelope.currentLevel = EffectsHelper::interpolateUnitU16(startLevel, activeTargetLevel, elapsedU16);
        envelope.targetLevel = activeTargetLevel;
        envelope.targetSequenceIndex = segmentIndex + 2U;
        // Remaining ticks in current cycle: (65536 - elapsedU16) / wholeRate
        const uint32_t remainingU16 = 65536U - static_cast<uint32_t>(elapsedU16);
        const uint32_t remainingDuration = std::max<uint32_t>(1U, remainingU16 / wholeRate);
        envelope.stepSize = computeChaseStep(envelope.currentLevel, envelope.targetLevel, remainingDuration);
        return envelope;
    }

    void ensureEnvelopeState(const std::size_t envelopeCount, const uint16_t maxBlend,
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

    void stepEnvelope(EnvelopeState& envelope, const std::size_t envelopeIndex, const uint16_t maxBlend,
                      uint32_t elapsedTicks)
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

    void advanceEnvelopeState(const EffectRenderingContext& timingContext, const uint16_t maxBlend)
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
            EnvelopeState& envelope = envelopes_[index];
            stepEnvelope(envelope, index, maxBlend, elapsedTicks);
        }
    }

    [[nodiscard]] uint16_t computePixelBlendLevel(const std::size_t pixelIndex, const std::size_t pixelCount) const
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
        const uint16_t fraction = EffectsHelper::scaleRatioToU16(remainder, denominator);
        const uint16_t leftLevel = envelopes_[leftIndex].currentLevel;
        const uint16_t rightLevel = envelopes_[leftIndex + 1U].currentLevel;
        return EffectsHelper::interpolateUnitU16(leftLevel, rightLevel, fraction);
    }

    [[nodiscard]] static Color blendColor(const Color& foreground, const Color& background, const uint16_t progress)
    {
        return Color{
            EffectsHelper::interpolateUnitU16(foreground['R'], background['R'], progress),
            EffectsHelper::interpolateUnitU16(foreground['G'], background['G'], progress),
            EffectsHelper::interpolateUnitU16(foreground['B'], background['B'], progress),
            EffectsHelper::interpolateUnitU16(foreground['C'], background['C'], progress),
            EffectsHelper::interpolateUnitU16(foreground['W'], background['W'], progress),
        };
    }

    FlickerOverlayParameterSettingsApplicator parameterSettingsApplicator_{};
    ParameterSettings settings_{};
    std::vector<EnvelopeState> envelopes_{};
    bool stateDirty_ = true;
};

} // namespace PicoLED::Render