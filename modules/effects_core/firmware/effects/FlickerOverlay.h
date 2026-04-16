#pragma once

#include <LumaLinkJson.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/BackgroundMode.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "render/BaseEffect.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"

namespace lumalink::render
{

struct FlickerOverlaySettingsPublic
{
    float cycleDurationSeconds;
    float flickerDepth;
    float density;
    effects_helper::BackgroundMode backgroundMode;
    uint32_t paletteStep;
};

struct FlickerOverlaySettingsNormalized
{
    effects_helper::rendering_rate_t cycleRate;
    uint16_t flickerDepth;
    uint16_t density;
    effects_helper::BackgroundMode backgroundMode;
    uint32_t paletteStep;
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

class FlickerOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x464C4B4Fu;
    static constexpr float DefaultCycleDurationSeconds = 1.0f;
    static constexpr uint16_t DefaultFlickerDepth = 22937U;
    static constexpr uint16_t DefaultDensity = 16384U;

    explicit FlickerOverlay() = default;

     uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const EffectParameterSet& parameters, EffectRenderingContext& context) override
    {
        const FlickerSettings updated = parameterSettingsApplicator_.apply(parameters, context, settings_);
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
    struct FlickerSettings
    {
        effects_helper::rendering_rate_t cycleRate = effects_helper::rateFromCycleDurationSeconds(DefaultCycleDurationSeconds);
        uint16_t flickerDepth = DefaultFlickerDepth;
        uint16_t density = DefaultDensity;
        effects_helper::BackgroundMode backgroundMode = effects_helper::BackgroundMode::Black;
        uint32_t paletteStep = effects_helper::DefaultPaletteStep;
    };

    struct EnvelopeState
    {
        uint16_t currentLevel = 0U;
        uint16_t targetLevel = 0U;
        uint16_t stepSize = 0U;
        uint32_t targetSequenceIndex = 1U;
    };

    class FlickerSettingsApplicator : public effects_helper::DynamicSettingsApplicator<FlickerSettings>
    {
      public:
        FlickerSettingsApplicator()
            : effects_helper::DynamicSettingsApplicator<FlickerSettings>(makeApplicators())
        {
        }

      private:
         static effects_helper::ParameterApplicatorMap<FlickerSettings> makeApplicators()
        {
            return effects_helper::ParameterApplicatorBuilder<FlickerSettings>()
                .addCycleDurationValue(effects_helper::CycleRateParameterId,
                                       [](FlickerSettings& settings, const effects_helper::rendering_rate_t value)
                                       { settings.cycleRate = value; })
                .addUnitIntervalValue(effects_helper::FlickerDepthParameterId,
                                      [](FlickerSettings& settings, const uint16_t value)
                                      { settings.flickerDepth = value; })
                .addUnitIntervalValue(effects_helper::DensityParameterId,
                                      [](FlickerSettings& settings, const uint16_t value)
                                      { settings.density = value; })
                .addEnumValue(effects_helper::BackgroundModeParameterId,
                              std::span<const std::pair<std::string_view, effects_helper::BackgroundMode>>(
                                  effects_helper::BackgroundModeMapping),
                              effects_helper::BackgroundMode::Fill,
                              [](FlickerSettings& settings, const effects_helper::BackgroundMode value)
                              { settings.backgroundMode = value; })
                .addParsedValue<uint32_t>(effects_helper::PaletteStepParameterId, &effects_helper::readPaletteStepValue,
                                          [](FlickerSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
    };

     static lw::colors::palettes::PaletteSampleOptions<lw::Color> makeSamplingOptions()
    {
        return effects_helper::makeDefaultSampleOptions();
    }

     static std::size_t computeEnvelopeCount(const std::size_t pixelCount, const uint16_t density)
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

     static uint32_t hash32(uint32_t value)
    {
        value += 0x9E3779B9u;
        value = (value ^ (value >> 16U)) * 0x85EBCA6Bu;
        value = (value ^ (value >> 13U)) * 0xC2B2AE35u;
        return value ^ (value >> 16U);
    }

     static uint16_t computeEnvelopeTargetLevel(const std::size_t envelopeIndex,
                                                             const uint32_t segmentIndex, const uint16_t maxBlend)
    {
        const uint32_t seed =
            hash32(static_cast<uint32_t>(envelopeIndex) * 0x27D4EB2Du ^ (segmentIndex * 0x165667B1u) ^ SyncTypeCode);
        const uint16_t first = static_cast<uint16_t>(seed >> 16U);
        const uint16_t second = static_cast<uint16_t>(hash32(seed ^ 0xA5A5A5A5u) >> 16U);
        const uint16_t biased = effects_helper::scaleUnitU16(first, second);
        return effects_helper::scaleUnitU16(maxBlend, biased);
    }

     static uint16_t computeChaseStep(const uint16_t currentLevel, const uint16_t targetLevel,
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

     static uint16_t advanceLevelTowardTarget(const uint16_t currentLevel, const uint16_t targetLevel,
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
        uint32_t wholeRate = static_cast<uint32_t>(settings_.cycleRate.wholeUnitsMagnitude());
        if (wholeRate == 0U)
        {
            wholeRate = 1U;
        }
        const uint32_t cycleDuration = 65536U / wholeRate;
        envelope.stepSize =
            computeChaseStep(envelope.currentLevel, envelope.targetLevel, std::max<uint32_t>(1U, cycleDuration));
    }

     EnvelopeState makeEnvelopeState(const std::size_t envelopeIndex, const uint16_t maxBlend,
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

     uint16_t computePixelBlendLevel(const std::size_t pixelIndex, const std::size_t pixelCount) const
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
        const uint16_t leftLevel = envelopes_[leftIndex].currentLevel;
        const uint16_t rightLevel = envelopes_[leftIndex + 1U].currentLevel;
        return effects_helper::interpolateUnitU16(leftLevel, rightLevel, fraction);
    }

     static lw::Color blendColor(const lw::Color& foreground, const lw::Color& background,
                                              const uint16_t progress)
    {
        return lw::Color{
            effects_helper::interpolateUnitU16(foreground['R'], background['R'], progress),
            effects_helper::interpolateUnitU16(foreground['G'], background['G'], progress),
            effects_helper::interpolateUnitU16(foreground['B'], background['B'], progress),
            effects_helper::interpolateUnitU16(foreground['C'], background['C'], progress),
            effects_helper::interpolateUnitU16(foreground['W'], background['W'], progress),
        };
    }

    FlickerSettingsApplicator parameterSettingsApplicator_{};
    FlickerSettings settings_{};
    std::vector<EnvelopeState> envelopes_{};
    bool stateDirty_ = true;
};

} // namespace lumalink::render

template <> struct lumalink::json::traits::object_fields<lumalink::render::FlickerOverlaySettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::FlickerOverlaySettingsPublic::cycleDurationSeconds,
        &lumalink::render::FlickerOverlaySettingsPublic::flickerDepth,
        &lumalink::render::FlickerOverlaySettingsPublic::density,
        &lumalink::render::FlickerOverlaySettingsPublic::backgroundMode,
        &lumalink::render::FlickerOverlaySettingsPublic::paletteStep);
};