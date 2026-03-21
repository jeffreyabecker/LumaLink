#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include "render/PaletteDomainCompat.h"
#include "render/BaseEffect.h"

namespace PicoLED::Render::EffectsHelper
{
// Fixed-point rate representation used by all shared timing helpers.
using rendering_rate_t = int32_t;

// Upgraded from Q5 to Q10 for finer-rate precision.
inline constexpr uint32_t RateQ5FractionalBits = 10U;
inline constexpr rendering_rate_t RateQ5Scale = rendering_rate_t{1} << RateQ5FractionalBits;

[[nodiscard]] inline constexpr rendering_rate_t rateToQ5(const rendering_rate_t integerRate)
{
    const int64_t scaled = static_cast<int64_t>(integerRate) * static_cast<int64_t>(RateQ5Scale);
    if (scaled > static_cast<int64_t>(std::numeric_limits<rendering_rate_t>::max()))
    {
        return std::numeric_limits<rendering_rate_t>::max();
    }

    if (scaled < static_cast<int64_t>(std::numeric_limits<rendering_rate_t>::min()))
    {
        return std::numeric_limits<rendering_rate_t>::min();
    }

    return static_cast<rendering_rate_t>(scaled);
}

[[nodiscard]] inline rendering_rate_t floatToRateQ5(const float floatRate)
{
    const float scaled = floatRate * static_cast<float>(RateQ5Scale);
    const float rounded = scaled >= 0.0f ? scaled + 0.5f : scaled - 0.5f;

    if (rounded > static_cast<float>(std::numeric_limits<rendering_rate_t>::max()))
    {
        return std::numeric_limits<rendering_rate_t>::max();
    }

    if (rounded < static_cast<float>(std::numeric_limits<rendering_rate_t>::min()))
    {
        return std::numeric_limits<rendering_rate_t>::min();
    }

    return static_cast<rendering_rate_t>(rounded);
}

[[nodiscard]] inline constexpr int64_t rateQ5Magnitude(const rendering_rate_t rateQ5)
{
    return rateQ5 < 0 ? -static_cast<int64_t>(rateQ5) : static_cast<int64_t>(rateQ5);
}

// Density divisor used by computeRateBasedScheduleHint. Yields roughly 2-second
// skip windows at the default rateToQ5(218) rate.
inline constexpr uint32_t DefaultScheduleHintDensity = 32U;

[[nodiscard]] inline int64_t computeRateIncrement(const uint32_t tickDelta, const rendering_rate_t rateQ5)
{
    return (static_cast<int64_t>(tickDelta) * static_cast<int64_t>(rateQ5)) >> RateQ5FractionalBits;
}

[[nodiscard]] inline uint16_t computeTickCyclePhaseU16(const EffectRenderingContext& timingContext,
                                                       const rendering_rate_t rateQ5)
{
    return static_cast<uint16_t>(computeRateIncrement(timingContext.tickIndex, rateQ5));
}

// Returns the palette domain index [0, PaletteDomainMaxIndex] at the current tick.
[[nodiscard]] inline size_t computeTickPalettePhaseIndex(const EffectRenderingContext& timingContext,
                                                         const rendering_rate_t rateQ5,
                                                         const uint16_t phaseOffsetFraction)
{
    static constexpr size_t PaletteDomainSize = static_cast<size_t>(PicoLED::PaletteDomainMaxIndex) + 1U;
    const size_t phaseOffset =
        (static_cast<uint64_t>(phaseOffsetFraction) * static_cast<uint64_t>(PaletteDomainSize - 1U) + 32767ULL) /
        65535ULL;

    const uint16_t phaseU16 = static_cast<uint16_t>(computeRateIncrement(timingContext.tickIndex, rateQ5));
    const size_t animatedPhase =
        static_cast<size_t>(static_cast<uint64_t>(phaseU16) * static_cast<uint64_t>(PaletteDomainSize) / 65536ULL);
    return (phaseOffset + animatedPhase) % PaletteDomainSize;
}

[[nodiscard]] inline size_t computeTickPalettePhaseIndex(const EffectRenderingContext& timingContext,
                                                         const rendering_rate_t rateQ5,
                                                         const float phaseOffsetFraction = 0.0f)
{
    const float clamped = std::clamp(phaseOffsetFraction, 0.0f, 1.0f);
    const uint16_t phaseOffsetFractionU16 = static_cast<uint16_t>((clamped * 65535.0f) + 0.5f);
    return computeTickPalettePhaseIndex(timingContext, rateQ5, phaseOffsetFractionU16);
}

[[nodiscard]] inline uint32_t computeRateBasedScheduleHint(const rendering_rate_t rateQ5,
                                                           const uint32_t densityDivisor = DefaultScheduleHintDensity)
{
    if (rateQ5 == 0U)
    {
        return 1U;
    }

    const uint32_t magnitude = static_cast<uint32_t>(rateQ5Magnitude(rateQ5));

    if (magnitude < static_cast<uint32_t>(RateQ5Scale))
    {
        return static_cast<uint32_t>(RateQ5Scale) / magnitude;
    }

    return std::max(uint32_t{1U}, (magnitude >> RateQ5FractionalBits) / densityDivisor);
}

[[nodiscard]] inline float sanitizeUnitInterval(const float value)
{
    return std::clamp(value, 0.0f, 1.0f);
}

[[nodiscard]] inline uint16_t sanitizeUnitIntervalU16(const float value)
{
    const float clamped = sanitizeUnitInterval(value);
    return static_cast<uint16_t>((clamped * 65535.0f) + 0.5f);
}

[[nodiscard]] inline uint16_t scaleUnitU16(const uint16_t value, const uint16_t factor)
{
    return static_cast<uint16_t>((static_cast<uint32_t>(value) * static_cast<uint32_t>(factor) + 32767U) / 65535U);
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

[[nodiscard]] inline uint16_t smoothstepUnitU16(const uint16_t progress)
{
    if (progress == 0U || progress == 65535U)
    {
        return progress;
    }

    static constexpr uint64_t UnitIntervalMaxU64 = 65535ULL;
    const uint64_t value = static_cast<uint64_t>(progress);
    const uint64_t numerator = (3ULL * value * value * UnitIntervalMaxU64) - (2ULL * value * value * value);
    const uint64_t denominator = UnitIntervalMaxU64 * UnitIntervalMaxU64;
    return static_cast<uint16_t>((numerator + (denominator / 2ULL)) / denominator);
}

[[nodiscard]] inline uint16_t scaleRatioToU16(const uint32_t numerator, const uint32_t denominator)
{
    if (denominator == 0 || numerator == 0)
    {
        return 0;
    }

    const uint32_t remainder = numerator % denominator;
    const uint64_t scaled = (static_cast<uint64_t>(remainder) * 65535ULL) + static_cast<uint64_t>(denominator / 2U);
    return static_cast<uint16_t>(scaled / static_cast<uint64_t>(denominator));
}
// Returns the palette domain index [0, PaletteDomainMaxIndex] at the current tick.
// rateQ5 = 0 returns phaseOffset only (frozen). Higher rateQ5 = faster palette scroll.

// Returns the seam blend state for travelling effects at the current tick.
// rateQ5 = 0 returns the default state (seam past all pixels; full foreground visible).
[[nodiscard]] inline uint16_t scaleClosedRatioToU16(const uint32_t numerator, const uint32_t denominator)
{
    if (denominator == 0U || numerator == 0U)
    {
        return 0U;
    }

    if (numerator >= denominator)
    {
        return 65535U;
    }

    const uint64_t scaled = (static_cast<uint64_t>(numerator) * 65535ULL) + static_cast<uint64_t>(denominator / 2U);
    return static_cast<uint16_t>(scaled / static_cast<uint64_t>(denominator));
}

} // namespace PicoLED::Render::EffectsHelper
