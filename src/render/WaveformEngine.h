#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <string_view>

#include "render/EffectsHelper.h"

namespace PicoLED::Render::WaveformEngine
{

using Waveform = EffectsHelper::Waveform;

inline constexpr std::string_view PhaseSkewParameterId = EffectsHelper::PhaseSkewParameterId;
static constexpr float SymmetricPhaseSkew = 0.5f;
static constexpr uint16_t UnitIntervalMax = 65535U;
static constexpr uint16_t SymmetricPhaseSkewU16 = UnitIntervalMax / 2U;

struct Settings
{
    uint32_t cycleTimeMs = 1000;
    Waveform waveform = Waveform::Sine;
    uint16_t phaseOffsetFraction = 0U;
    uint16_t phaseSkew = SymmetricPhaseSkewU16;
    uint16_t minimumLevel = 0U;
    uint16_t maximumLevel = UnitIntervalMax;
};

[[nodiscard]] inline float sanitizeUnitInterval(const float value)
{
    return std::clamp(value, 0.0f, 1.0f);
}

[[nodiscard]] inline uint16_t sanitizeUnitIntervalU16(const float value)
{
    const float clamped = sanitizeUnitInterval(value);
    return static_cast<uint16_t>(clamped * static_cast<float>(UnitIntervalMax));
}

[[nodiscard]] inline float unitIntervalU16ToFloat(const uint16_t value)
{
    return static_cast<float>(value) / static_cast<float>(UnitIntervalMax);
}

[[nodiscard]] inline uint16_t scaleUnitU16(const uint16_t value, const uint16_t factor)
{
    return static_cast<uint16_t>((static_cast<uint32_t>(value) * static_cast<uint32_t>(factor) + 32767U) /
                                 static_cast<uint32_t>(UnitIntervalMax));
}

[[nodiscard]] inline uint16_t interpolateUnitU16(const uint16_t start, const uint16_t end, const uint16_t factor)
{
    if (start == end)
    {
        return start;
    }

    if (start < end)
    {
        return static_cast<uint16_t>(start + scaleUnitU16(static_cast<uint16_t>(end - start), factor));
    }

    return static_cast<uint16_t>(start - scaleUnitU16(static_cast<uint16_t>(start - end), factor));
}

[[nodiscard]] inline uint16_t scaleRatioToU16(const uint32_t numerator, const uint32_t denominator)
{
    if (denominator == 0U || numerator == 0U)
    {
        return 0U;
    }

    uint32_t remainder = numerator % denominator;
    uint16_t scaled = 0U;

    for (uint8_t bit = 0; bit < 16; ++bit)
    {
        scaled = static_cast<uint16_t>(scaled << 1U);

        const uint32_t gap = denominator - remainder;
        if (remainder >= gap)
        {
            remainder -= gap;
            scaled = static_cast<uint16_t>(scaled | 0x0001U);
        }
        else
        {
            remainder += remainder;
        }
    }

    return scaled;
}

[[nodiscard]] inline uint16_t computeCyclePhaseU16(const uint32_t frameNumber, const uint32_t cycleTimeMs)
{
    if (cycleTimeMs == 0U)
    {
        return 0U;
    }

    const uint32_t remainder = frameNumber % cycleTimeMs;
    return scaleRatioToU16(remainder, cycleTimeMs);
}

[[nodiscard]] inline uint16_t sampleEnvelopeLut(const std::array<uint16_t, 257>& lut, const uint16_t phase)
{
    const uint16_t segmentIndex = static_cast<uint16_t>(phase >> 8U);
    const uint16_t fraction = static_cast<uint16_t>(static_cast<uint32_t>(phase & 0x00FFU) * 257U);
    return interpolateUnitU16(lut[segmentIndex], lut[segmentIndex + 1U], fraction);
}

[[nodiscard]] inline const std::array<uint16_t, 257>& sineEnvelopeLut()
{
    static const std::array<uint16_t, 257> lut = []()
    {
        std::array<uint16_t, 257> values{};
        for (size_t index = 0; index < values.size(); ++index)
        {
            const float normalizedPhase = static_cast<float>(index) / 256.0f;
            values[index] =
                sanitizeUnitIntervalU16(0.5f * (1.0f + std::cos(normalizedPhase * 2.0f * std::numbers::pi_v<float>)));
        }

        return values;
    }();

    return lut;
}

[[nodiscard]] inline const std::array<uint16_t, 257>& easedBreatheEnvelopeLut()
{
    static const std::array<uint16_t, 257> lut = []()
    {
        std::array<uint16_t, 257> values{};
        for (size_t index = 0; index < values.size(); ++index)
        {
            const float normalizedPhase = static_cast<float>(index) / 256.0f;
            const float triangle = 2.0f * std::abs(normalizedPhase - 0.5f);
            values[index] = sanitizeUnitIntervalU16(triangle * triangle * triangle *
                                                    (triangle * ((triangle * 6.0f) - 15.0f) + 10.0f));
        }

        return values;
    }();

    return lut;
}

[[nodiscard]] inline uint16_t computeEnvelopeU16(const uint16_t phase, const Waveform waveform)
{
    switch (waveform)
    {
        case Waveform::Triangle:
        {
            const uint32_t distance =
                phase > 32768U ? static_cast<uint32_t>(phase - 32768U) : static_cast<uint32_t>(32768U - phase);
            return static_cast<uint16_t>(std::min<uint32_t>(65535U, distance * 2U));
        }

        case Waveform::Saw:
            return static_cast<uint16_t>(65535U - phase);

        case Waveform::Pulse:
            return phase < 32768U ? 65535U : 0U;

        case Waveform::EasedBreathe:
            return sampleEnvelopeLut(easedBreatheEnvelopeLut(), phase);

        case Waveform::Sine:
        default:
            return sampleEnvelopeLut(sineEnvelopeLut(), phase);
    }
}

[[nodiscard]] inline float applyPhaseSkew(const float normalizedPhase, const float phaseSkew);

[[nodiscard]] inline uint16_t computeLevelForPhaseU16(const uint16_t phase, const Settings& settings)
{
    const uint16_t lowerLevel = std::min(settings.minimumLevel, settings.maximumLevel);
    const uint16_t upperLevel = std::max(settings.minimumLevel, settings.maximumLevel);
    const uint16_t shiftedPhase = static_cast<uint16_t>(phase + settings.phaseOffsetFraction);
    const float normalizedPhase = unitIntervalU16ToFloat(shiftedPhase);
    const float skewedPhase = applyPhaseSkew(normalizedPhase, unitIntervalU16ToFloat(settings.phaseSkew));
    const uint16_t skewedPhaseU16 = sanitizeUnitIntervalU16(skewedPhase);
    const uint16_t envelope = computeEnvelopeU16(skewedPhaseU16, settings.waveform);
    return interpolateUnitU16(lowerLevel, upperLevel, envelope);
}

[[nodiscard]] inline float applyPhaseSkew(const float normalizedPhase, const float phaseSkew)
{
    const float clampedPhase = sanitizeUnitInterval(normalizedPhase);
    const float clampedSkew = sanitizeUnitInterval(phaseSkew);

    if (clampedSkew <= 0.0f)
    {
        return clampedPhase <= 0.0f ? 0.0f : 0.5f + (clampedPhase * 0.5f);
    }

    if (clampedSkew >= 1.0f)
    {
        return clampedPhase >= 1.0f ? 1.0f : clampedPhase * 0.5f;
    }

    if (clampedPhase < clampedSkew)
    {
        return 0.5f * (clampedPhase / clampedSkew);
    }

    return 0.5f + (0.5f * ((clampedPhase - clampedSkew) / (1.0f - clampedSkew)));
}

[[nodiscard]] inline uint16_t computeLevelU16(const uint32_t frameNumber, const Settings& settings)
{
    const uint16_t upperLevel = std::max(settings.minimumLevel, settings.maximumLevel);

    if (settings.cycleTimeMs == 0U)
    {
        return upperLevel;
    }

    const uint16_t cyclePhase = computeCyclePhaseU16(frameNumber, settings.cycleTimeMs);
    return computeLevelForPhaseU16(cyclePhase, settings);
}

[[nodiscard]] inline float computeLevel(const uint32_t frameNumber, const Settings& settings)
{
    return static_cast<float>(computeLevelU16(frameNumber, settings)) / 65535.0f;
}

class WaveFormSampler
{
  public:
    explicit constexpr WaveFormSampler(WaveformEngine::Settings settings) : _settings(settings) {}

    constexpr uint16_t operator()(size_t frameNumber) const
    {
        return WaveformEngine::computeLevelU16(frameNumber, _settings);
    }

  private:
    WaveformEngine::Settings _settings;
};

} // namespace PicoLED::Render::WaveformEngine