#pragma once

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>
#include "render/PaletteDomainCompat.h"
#include "render/BaseEffect.h"
#include "render/effects/FixedQ.h"

namespace lumalink::render::effects_helper
{
// Shared timing helpers store signed Q10 rates in a wrapped fixed-point type.
using rendering_rate_t = FixedQ<21U, 10U, int32_t>;

inline constexpr uint32_t RateFractionalBits = static_cast<uint32_t>(rendering_rate_t::kFractionalBits);
inline constexpr rendering_rate_t::underlying_type RateScale = rendering_rate_t::kScale;

[[nodiscard]] inline constexpr rendering_rate_t rateFromRawValue(const rendering_rate_t::underlying_type rawValue)
{
    return rendering_rate_t::fromRaw(rawValue);
}

[[nodiscard]] inline constexpr rendering_rate_t rateFromWholeUnits(const int32_t integerRate)
{
    return rendering_rate_t::fromInteger(integerRate);
}

[[nodiscard]] inline rendering_rate_t rateFromFloatUnits(const float floatRate)
{
    return rendering_rate_t::fromFloat(floatRate);
}

[[nodiscard]] inline constexpr int64_t rateMagnitude(const rendering_rate_t rate)
{
    return rate.magnitude();
}

// Density divisor used by computeRateBasedScheduleHint.
// Target roughly 48 rendered samples per full cycle, which preserves the
// existing ~6-tick hint for the 10-second default fill cadence while forcing
// faster cycles back toward per-tick rendering.
inline constexpr uint32_t DefaultScheduleHintDensity = 48U;

[[nodiscard]] inline int64_t computeRateIncrement(const uint32_t tickDelta, const rendering_rate_t rate)
{
    return (static_cast<int64_t>(tickDelta) * static_cast<int64_t>(rate.rawValue())) >> RateFractionalBits;
}

[[nodiscard]] inline uint16_t computeTickCyclePhaseU16(const EffectRenderingContext& timingContext,
                                                       const rendering_rate_t rate)
{
    return static_cast<uint16_t>(computeRateIncrement(timingContext.tickIndex, rate));
}

// Returns the palette domain index [0, PaletteDomainMaxIndex] at the current tick.
[[nodiscard]] inline size_t computeTickPalettePhaseIndex(const EffectRenderingContext& timingContext,
                                                         const rendering_rate_t rate,
                                                         const uint16_t phaseOffsetFraction)
{
    static constexpr size_t PaletteDomainSize = static_cast<size_t>(lumalink::PaletteDomainMaxIndex) + 1U;
    const size_t phaseOffset =
        (static_cast<uint64_t>(phaseOffsetFraction) * static_cast<uint64_t>(PaletteDomainSize - 1U) + 32767ULL) /
        65535ULL;

    const uint16_t phaseU16 = static_cast<uint16_t>(computeRateIncrement(timingContext.tickIndex, rate));
    const size_t animatedPhase =
        static_cast<size_t>(static_cast<uint64_t>(phaseU16) * static_cast<uint64_t>(PaletteDomainSize) / 65536ULL);
    return (phaseOffset + animatedPhase) % PaletteDomainSize;
}

[[nodiscard]] inline size_t computeTickPalettePhaseIndex(const EffectRenderingContext& timingContext,
                                                         const rendering_rate_t rate,
                                                         const float phaseOffsetFraction = 0.0f)
{
    const float clamped = std::clamp(phaseOffsetFraction, 0.0f, 1.0f);
    const uint16_t phaseOffsetFractionU16 = static_cast<uint16_t>((clamped * 65535.0f) + 0.5f);
    return computeTickPalettePhaseIndex(timingContext, rate, phaseOffsetFractionU16);
}

[[nodiscard]] inline uint32_t computeRateBasedScheduleHint(const rendering_rate_t rate,
                                                           const uint32_t densityDivisor = DefaultScheduleHintDensity)
{
    if (rate.isZero())
    {
        return 1U;
    }

    const uint64_t magnitude = static_cast<uint64_t>(rateMagnitude(rate));
    const uint64_t cycleTicks = ((65536ULL * static_cast<uint64_t>(RateScale)) + magnitude - 1ULL) / magnitude;
    return std::max(uint32_t{1U}, static_cast<uint32_t>(cycleTicks / densityDivisor));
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
// rate = 0 returns phaseOffset only (frozen). Higher rate = faster palette scroll.

// Returns the seam blend state for travelling effects at the current tick.
// rate = 0 returns the default state (seam past all pixels; full foreground visible).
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

} // namespace lumalink::render::effects_helper
