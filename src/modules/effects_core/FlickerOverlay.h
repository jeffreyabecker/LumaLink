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
    static constexpr uint32_t DefaultCycleTimeMs = 900;
    static constexpr uint16_t DefaultFlickerDepth = 22937U;
    static constexpr uint16_t DefaultDensity = 16384U;

    explicit FlickerOverlay(const uint32_t defaultFrameDelayMs = BaseEffect::DefaultFrameDelayMs)
        : BaseEffect(defaultFrameDelayMs)
    {
    }

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        const ParameterSettings updated = EffectsHelper::applySettingsFromParameters(parameters, settings_);
        stateDirty_ = stateDirty_ || updated.cycleTimeMs != settings_.cycleTimeMs ||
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
    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette, const uint32_t frameNumber) override
    {
        if (pixels.size() == 0U)
        {
            return defaultFrameDelayMs();
        }

        EffectsHelper::updatePalette(palette, settings_);

        const uint16_t maxBlend = settings_.flickerDepth;
        const std::size_t envelopeCount = computeEnvelopeCount(pixels.size(), settings_.density);
        if (maxBlend == 0U || envelopeCount == 0U)
        {
            return defaultFrameDelayMs();
        }

        const auto options = makeSamplingOptions();
        const EffectsHelper::BackgroundColorSampler backgroundSampler(palette, settings_.backgroundMode, options);
        ensureEnvelopeState(envelopeCount, maxBlend, frameNumber);
        advanceEnvelopeState(frameNumber, maxBlend);

        for (std::size_t index = 0; index < pixels.size(); ++index)
        {
            const uint16_t blendLevel = computePixelBlendLevel(index, pixels.size());
            if (blendLevel == 0U)
            {
                continue;
            }

            pixels[index] = blendColor(pixels[index], backgroundSampler(index), blendLevel);
        }

        return defaultFrameDelayMs();
    }

  private:
    struct ParameterSettings
    {
        uint32_t cycleTimeMs = DefaultCycleTimeMs;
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
        uint32_t residualMs = 0U;
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<Color> makeSamplingOptions()
    {
        lw::colors::palettes::PaletteSampleOptions<Color> options;
        options.wrapMode = lw::colors::palettes::WrapMode::Circular;
        options.blendMode = lw::colors::palettes::BlendMode::Linear;
        return options;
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

    [[nodiscard]] static uint16_t computeEnvelopeBlendLevel(const std::size_t envelopeIndex, const uint32_t frameNumber,
                                                            const uint32_t cycleTimeMs, const uint16_t maxBlend)
    {
        if (cycleTimeMs == 0U)
        {
            return computeEnvelopeTargetLevel(envelopeIndex, 0U, maxBlend);
        }

        const uint32_t timeOffset = hash32(static_cast<uint32_t>(envelopeIndex) ^ SyncTypeCode) % cycleTimeMs;
        const uint32_t adjustedFrameNumber = frameNumber + timeOffset;
        const uint32_t segmentIndex = adjustedFrameNumber / cycleTimeMs;
        const uint32_t elapsedWithinSegment = adjustedFrameNumber % cycleTimeMs;
        const uint16_t segmentProgress = EffectsHelper::scaleRatioToU16(elapsedWithinSegment, cycleTimeMs);

        const uint16_t startLevel = computeEnvelopeTargetLevel(envelopeIndex, segmentIndex, maxBlend);
        const uint16_t endLevel = computeEnvelopeTargetLevel(envelopeIndex, segmentIndex + 1U, maxBlend);
        return EffectsHelper::interpolateUnitU16(startLevel, endLevel, segmentProgress);
    }

    [[nodiscard]] static uint16_t computeChaseStep(const uint16_t currentLevel, const uint16_t targetLevel,
                                                   const uint32_t cycleTicks)
    {
        if (currentLevel == targetLevel)
        {
            return 0U;
        }

        const uint32_t distance = currentLevel < targetLevel ? static_cast<uint32_t>(targetLevel - currentLevel)
                                                             : static_cast<uint32_t>(currentLevel - targetLevel);
        const uint32_t ticks = std::max<uint32_t>(1U, cycleTicks);
        return static_cast<uint16_t>(std::max<uint32_t>(1U, (distance + ticks - 1U) / ticks));
    }

    [[nodiscard]] uint32_t computeCycleTicks() const
    {
        if (settings_.cycleTimeMs == 0U)
        {
            return 0U;
        }

        return std::max<uint32_t>(1U, (settings_.cycleTimeMs + defaultFrameDelayMs() - 1U) / defaultFrameDelayMs());
    }

    [[nodiscard]] static uint16_t advanceLevelTowardTarget(const uint16_t currentLevel, const uint16_t targetLevel,
                                                           const uint16_t stepSize)
    {
        if (currentLevel == targetLevel || stepSize == 0U)
        {
            return currentLevel;
        }

        if (currentLevel < targetLevel)
        {
            const uint32_t advanced = static_cast<uint32_t>(currentLevel) + stepSize;
            return static_cast<uint16_t>(std::min<uint32_t>(targetLevel, advanced));
        }

        return static_cast<uint16_t>(currentLevel - std::min<uint16_t>(stepSize, currentLevel - targetLevel));
    }

    void retargetEnvelope(EnvelopeState& envelope, const std::size_t envelopeIndex, const uint16_t maxBlend)
    {
        const uint32_t cycleTicks = computeCycleTicks();
        if (cycleTicks == 0U)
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
        envelope.stepSize = computeChaseStep(envelope.currentLevel, envelope.targetLevel, cycleTicks);
    }

    [[nodiscard]] EnvelopeState makeEnvelopeState(const std::size_t envelopeIndex, const uint16_t maxBlend,
                                                  const uint32_t frameNumber) const
    {
        EnvelopeState envelope{};
        if (settings_.cycleTimeMs == 0U)
        {
            envelope.currentLevel = computeEnvelopeTargetLevel(envelopeIndex, 0U, maxBlend);
            envelope.targetLevel = envelope.currentLevel;
            envelope.stepSize = 0U;
            envelope.targetSequenceIndex = 1U;
            envelope.residualMs = 0U;
            return envelope;
        }

        const uint32_t cycleTicks = computeCycleTicks();
        const uint32_t timeOffset = hash32(static_cast<uint32_t>(envelopeIndex) ^ SyncTypeCode) % settings_.cycleTimeMs;
        const uint32_t adjustedFrameNumber = frameNumber + timeOffset;
        const uint32_t segmentIndex = adjustedFrameNumber / settings_.cycleTimeMs;
        const uint32_t elapsedWithinSegment = adjustedFrameNumber % settings_.cycleTimeMs;

        const uint16_t startLevel = computeEnvelopeTargetLevel(envelopeIndex, segmentIndex, maxBlend);
        const uint16_t activeTargetLevel = computeEnvelopeTargetLevel(envelopeIndex, segmentIndex + 1U, maxBlend);
        const uint16_t segmentProgress = EffectsHelper::scaleRatioToU16(elapsedWithinSegment, settings_.cycleTimeMs);

        envelope.currentLevel = EffectsHelper::interpolateUnitU16(startLevel, activeTargetLevel, segmentProgress);
        envelope.targetLevel = activeTargetLevel;
        envelope.targetSequenceIndex = segmentIndex + 2U;
        envelope.residualMs = elapsedWithinSegment % defaultFrameDelayMs();

        const uint32_t elapsedTicks = std::min<uint32_t>(cycleTicks, elapsedWithinSegment / defaultFrameDelayMs());
        const uint32_t remainingTicks =
            std::max<uint32_t>(1U, cycleTicks > elapsedTicks ? cycleTicks - elapsedTicks : 1U);
        envelope.stepSize = computeChaseStep(envelope.currentLevel, envelope.targetLevel, remainingTicks);
        return envelope;
    }

    void ensureEnvelopeState(const std::size_t envelopeCount, const uint16_t maxBlend, const uint32_t frameNumber)
    {
        if (!stateDirty_ && envelopes_.size() == envelopeCount)
        {
            return;
        }

        envelopes_.resize(envelopeCount);
        for (std::size_t index = 0; index < envelopeCount; ++index)
        {
            envelopes_[index] = makeEnvelopeState(index, maxBlend, frameNumber);
        }

        stateDirty_ = false;
    }

    void stepEnvelope(EnvelopeState& envelope, const std::size_t envelopeIndex, const uint16_t maxBlend)
    {
        if (envelope.currentLevel == envelope.targetLevel)
        {
            retargetEnvelope(envelope, envelopeIndex, maxBlend);
        }

        envelope.currentLevel =
            advanceLevelTowardTarget(envelope.currentLevel, envelope.targetLevel, envelope.stepSize);
        if (envelope.currentLevel == envelope.targetLevel)
        {
            retargetEnvelope(envelope, envelopeIndex, maxBlend);
        }
    }

    void advanceEnvelopeState(const uint32_t frameNumber, const uint16_t maxBlend)
    {
        if (settings_.cycleTimeMs == 0U || envelopes_.empty())
        {
            return;
        }

        const uint32_t elapsedMs =
            renderedFrames_ == 0U || frameNumber <= lastFrameNumber_ ? 0U : frameNumber - lastFrameNumber_;
        if (elapsedMs == 0U)
        {
            return;
        }

        for (std::size_t index = 0; index < envelopes_.size(); ++index)
        {
            EnvelopeState& envelope = envelopes_[index];
            envelope.residualMs += elapsedMs;
            while (envelope.residualMs >= defaultFrameDelayMs())
            {
                envelope.residualMs -= defaultFrameDelayMs();
                stepEnvelope(envelope, index, maxBlend);
            }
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

    ParameterSettings settings_{};
    std::vector<EnvelopeState> envelopes_{};
    bool stateDirty_ = true;
};

} // namespace PicoLED::Render