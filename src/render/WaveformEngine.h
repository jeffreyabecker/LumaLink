#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <string_view>

#include "render/EffectsHelper.h"

namespace lumalink::render::waveform_engine
{

using Waveform = effects_helper::Waveform;
using waveform_value_t = uint16_t;

inline constexpr std::string_view PhaseSkewParameterId = effects_helper::PhaseSkewParameterId;
static constexpr float SymmetricPhaseSkew = 0.5f;
static constexpr waveform_value_t UnitIntervalMax = 65535U;
static constexpr waveform_value_t SymmetricPhaseSkewValue = 32768U;

struct Settings
{
    effects_helper::rendering_rate_t cycleRate = effects_helper::rateFromCycleDurationSeconds(1.0f);
    Waveform waveform = Waveform::Sine;
    waveform_value_t phaseOffsetFraction = 0U;
    waveform_value_t phaseSkew = SymmetricPhaseSkewValue;
    waveform_value_t minimumLevel = 0U;
    waveform_value_t maximumLevel = UnitIntervalMax;
};

[[nodiscard]] inline float unitIntervalToFloat(const waveform_value_t value)
{
    return static_cast<float>(value) / static_cast<float>(UnitIntervalMax);
}

[[nodiscard]] inline waveform_value_t sampleEnvelopeLut(const std::array<waveform_value_t, 257>& lut,
                                                        const waveform_value_t phase)
{
    const waveform_value_t segmentIndex = static_cast<waveform_value_t>(phase >> 8U);
    const waveform_value_t fraction = static_cast<waveform_value_t>(static_cast<uint32_t>(phase & 0x00FFU) * 257U);
    return effects_helper::interpolateUnitU16(lut[segmentIndex], lut[segmentIndex + 1U], fraction);
}

[[nodiscard]] inline const std::array<waveform_value_t, 257>& sineEnvelopeLut()
{
    static const std::array<waveform_value_t, 257> lut = []()
    {
        std::array<waveform_value_t, 257> values{};
        for (size_t index = 0; index < values.size(); ++index)
        {
            const float normalizedPhase = static_cast<float>(index) / 256.0f;
            values[index] = effects_helper::sanitizeUnitIntervalU16(
                0.5f * (1.0f + std::cos(normalizedPhase * 2.0f * std::numbers::pi_v<float>)));
        }

        return values;
    }();

    return lut;
}

[[nodiscard]] inline const std::array<waveform_value_t, 257>& easedBreatheEnvelopeLut()
{
    static const std::array<waveform_value_t, 257> lut = []()
    {
        std::array<waveform_value_t, 257> values{};
        for (size_t index = 0; index < values.size(); ++index)
        {
            const float normalizedPhase = static_cast<float>(index) / 256.0f;
            const float triangle = 2.0f * std::abs(normalizedPhase - 0.5f);
            values[index] = effects_helper::sanitizeUnitIntervalU16(triangle * triangle * triangle *
                                                                   (triangle * ((triangle * 6.0f) - 15.0f) + 10.0f));
        }

        return values;
    }();

    return lut;
}

[[nodiscard]] inline waveform_value_t computeEnvelope(const waveform_value_t phase, const Waveform waveform)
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

[[nodiscard]] inline waveform_value_t applyPhaseSkew(const waveform_value_t phase, const waveform_value_t phaseSkew)
{
    if (phaseSkew == 0U)
    {
        return phase == 0U ? 0U : effects_helper::interpolateUnitU16(SymmetricPhaseSkewValue, UnitIntervalMax, phase);
    }

    if (phaseSkew == UnitIntervalMax)
    {
        return phase == UnitIntervalMax ? UnitIntervalMax
                                        : effects_helper::interpolateUnitU16(0U, SymmetricPhaseSkewValue, phase);
    }

    if (phase < phaseSkew)
    {
        const waveform_value_t normalizedPhase = effects_helper::scaleClosedRatioToU16(phase, phaseSkew);
        return effects_helper::scaleUnitU16(normalizedPhase, SymmetricPhaseSkewValue);
    }

    const waveform_value_t normalizedPhase = effects_helper::scaleClosedRatioToU16(
        static_cast<uint32_t>(phase - phaseSkew), static_cast<uint32_t>(UnitIntervalMax - phaseSkew));
    return effects_helper::interpolateUnitU16(SymmetricPhaseSkewValue, UnitIntervalMax, normalizedPhase);
}

[[nodiscard]] inline waveform_value_t computeLevelForPhase(const waveform_value_t phase, const Settings& settings)
{
    const waveform_value_t lowerLevel = std::min(settings.minimumLevel, settings.maximumLevel);
    const waveform_value_t upperLevel = std::max(settings.minimumLevel, settings.maximumLevel);
    const waveform_value_t shiftedPhase = static_cast<waveform_value_t>(phase + settings.phaseOffsetFraction);
    const waveform_value_t skewedPhase = applyPhaseSkew(shiftedPhase, settings.phaseSkew);
    const waveform_value_t envelope = computeEnvelope(skewedPhase, settings.waveform);
    return effects_helper::interpolateUnitU16(lowerLevel, upperLevel, envelope);
}

[[nodiscard]] inline waveform_value_t computeLevel(const EffectRenderingContext& timingContext,
                                                   const Settings& settings)
{
    const waveform_value_t upperLevel = std::max(settings.minimumLevel, settings.maximumLevel);

    if (settings.cycleRate == 0)
    {
        return upperLevel;
    }

    const waveform_value_t cyclePhase = effects_helper::computeTickCyclePhaseU16(timingContext, settings.cycleRate);
    return computeLevelForPhase(cyclePhase, settings);
}

class WaveFormSampler
{
  public:
    explicit constexpr WaveFormSampler(WaveformEngine::Settings settings) : _settings(settings) {}

    constexpr waveform_value_t operator()(size_t spatialPhase) const
    {
        return WaveformEngine::computeLevelForPhase(static_cast<waveform_value_t>(spatialPhase), _settings);
    }

  private:
    WaveformEngine::Settings _settings;
};

} // namespace lumalink::render::waveform_engine