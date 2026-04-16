#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>

#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/Waveform.h"

namespace lumalink::effects::waveform_engine
{

using Waveform = lumalink::effects::Waveform;
using waveform_value_t = uint16_t;

static constexpr float SymmetricPhaseSkew = 0.5f;
static constexpr waveform_value_t UnitIntervalMax = 65535U;
static constexpr waveform_value_t SymmetricPhaseSkewValue = 32768U;

struct Settings
{
    lumalink::effects::rendering_rate_t cycleRate = lumalink::effects::rateFromCycleDurationSeconds(1.0f);
    Waveform waveform = Waveform::Sine;
    waveform_value_t phaseOffsetFraction = 0U;
    waveform_value_t phaseSkew = SymmetricPhaseSkewValue;
    waveform_value_t minimumLevel = 0U;
    waveform_value_t maximumLevel = UnitIntervalMax;
};

 inline float unitIntervalToFloat(const waveform_value_t value)
{
    return static_cast<float>(value) / static_cast<float>(UnitIntervalMax);
}

 inline waveform_value_t sampleEnvelopeLut(const std::array<waveform_value_t, 257>& lut,
                                                        const waveform_value_t phase)
{
    const waveform_value_t segmentIndex = static_cast<waveform_value_t>(phase >> 8U);
    const waveform_value_t fraction = static_cast<waveform_value_t>(static_cast<uint32_t>(phase & 0x00FFU) * 257U);
    return lumalink::effects::interpolateUnitU16(lut[segmentIndex], lut[segmentIndex + 1U], fraction);
}

 inline const std::array<waveform_value_t, 257>& sineEnvelopeLut()
{
    static const std::array<waveform_value_t, 257> lut = []()
    {
        std::array<waveform_value_t, 257> values{};
        for (size_t index = 0; index < values.size(); ++index)
        {
            const float normalizedPhase = static_cast<float>(index) / 256.0f;
            values[index] = lumalink::effects::sanitizeUnitIntervalU16(
                0.5f * (1.0f + std::cos(normalizedPhase * 2.0f * std::numbers::pi_v<float>)));
        }

        return values;
    }();

    return lut;
}

 inline const std::array<waveform_value_t, 257>& easedBreatheEnvelopeLut()
{
    static const std::array<waveform_value_t, 257> lut = []()
    {
        std::array<waveform_value_t, 257> values{};
        for (size_t index = 0; index < values.size(); ++index)
        {
            const float normalizedPhase = static_cast<float>(index) / 256.0f;
            const float triangle = 2.0f * std::abs(normalizedPhase - 0.5f);
            values[index] = lumalink::effects::sanitizeUnitIntervalU16(triangle * triangle * triangle *
                                                                    (triangle * ((triangle * 6.0f) - 15.0f) + 10.0f));
        }

        return values;
    }();

    return lut;
}

 inline waveform_value_t computeEnvelope(const waveform_value_t phase, const Waveform waveform)
{
    switch (waveform)
    {
        case Waveform::Triangle:
        {
            const uint32_t distance =
                phase > 32768U ? static_cast<uint32_t>(phase - 32768U) : static_cast<uint32_t>(32768U - phase);
            return static_cast<waveform_value_t>(std::min<uint32_t>(65535U, distance * 2U));
        }

        case Waveform::Saw:
            return static_cast<waveform_value_t>(65535U - phase);

        case Waveform::Pulse:
            return phase < 32768U ? 65535U : 0U;

        case Waveform::EasedBreathe:
            return sampleEnvelopeLut(easedBreatheEnvelopeLut(), phase);

        case Waveform::Sine:
        default:
            return sampleEnvelopeLut(sineEnvelopeLut(), phase);
    }
}

 inline waveform_value_t applyPhaseSkew(const waveform_value_t phase, const waveform_value_t phaseSkew)
{
    if (phaseSkew == 0U)
    {
        return phase == 0U ? 0U
                   : lumalink::effects::interpolateUnitU16(SymmetricPhaseSkewValue, UnitIntervalMax, phase);
    }

    if (phaseSkew == UnitIntervalMax)
    {
        return phase == UnitIntervalMax ? UnitIntervalMax
                                        : lumalink::effects::interpolateUnitU16(0U, SymmetricPhaseSkewValue, phase);
    }

    if (phase < phaseSkew)
    {
        const waveform_value_t normalizedPhase = lumalink::effects::scaleClosedRatioToU16(phase, phaseSkew);
        return lumalink::effects::scaleUnitU16(normalizedPhase, SymmetricPhaseSkewValue);
    }

    const waveform_value_t normalizedPhase = lumalink::effects::scaleClosedRatioToU16(
        static_cast<uint32_t>(phase - phaseSkew), static_cast<uint32_t>(UnitIntervalMax - phaseSkew));
    return lumalink::effects::interpolateUnitU16(SymmetricPhaseSkewValue, UnitIntervalMax, normalizedPhase);
}

 inline waveform_value_t computeLevelForPhase(const waveform_value_t phase, const Settings& settings)
{
    const waveform_value_t lowerLevel = std::min(settings.minimumLevel, settings.maximumLevel);
    const waveform_value_t upperLevel = std::max(settings.minimumLevel, settings.maximumLevel);
    const waveform_value_t shiftedPhase = static_cast<waveform_value_t>(phase + settings.phaseOffsetFraction);
    const waveform_value_t skewedPhase = applyPhaseSkew(shiftedPhase, settings.phaseSkew);
    const waveform_value_t envelope = computeEnvelope(skewedPhase, settings.waveform);
    return lumalink::effects::interpolateUnitU16(lowerLevel, upperLevel, envelope);
}

 inline waveform_value_t computeLevel(const render::EffectRenderingContext& timingContext,
                                                   const Settings& settings)
{
    const waveform_value_t upperLevel = std::max(settings.minimumLevel, settings.maximumLevel);

    if (settings.cycleRate == 0)
    {
        return upperLevel;
    }

    const waveform_value_t cyclePhase = lumalink::effects::computeTickCyclePhaseU16(timingContext, settings.cycleRate);
    return computeLevelForPhase(cyclePhase, settings);
}

class WaveFormSampler
{
  public:
    explicit constexpr WaveFormSampler(Settings settings) : _settings(settings) {}

    constexpr waveform_value_t operator()(size_t spatialPhase) const
    {
        return computeLevelForPhase(static_cast<waveform_value_t>(spatialPhase), _settings);
    }

  private:
    Settings _settings;
};

} // namespace lumalink::effects::waveform_engine