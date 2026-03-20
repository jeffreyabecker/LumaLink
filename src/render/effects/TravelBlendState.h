#pragma once

#include <cstdint>
#include "render/BaseEffect.h"
#include "render/effects/FixedPoint.h"

namespace PicoLED::Render::EffectsHelper
{
// All _rate parameters are stored as Q5 fixed-point (see RateQ5FractionalBits).
// rateToQ5(218) ≈ 10-second cycle at 30 FPS; rateToQ5(2185) ≈ 1-second cycle at 30 FPS.
// Sub-1 rates: Q5=16 (rate 0.5) produces a visible phase change every 2 ticks.
// Uses uint64_t intermediate to avoid overflow before the right-shift.

struct TravelBlendState
{
    uint16_t seamPosition = 65535U;
};

// Returns the palette domain index [0, PaletteDomainMaxIndex] at the current tick.
// rateQ5 = 0 returns phaseOffset only (frozen). Higher rateQ5 = faster palette scroll.

// Returns the seam blend state for travelling effects at the current tick.
// rateQ5 = 0 returns the default state (seam past all pixels; full foreground visible).
[[nodiscard]] uint16_t scaleClosedRatioToU16(const uint32_t numerator, const uint32_t denominator);

[[nodiscard]] inline TravelBlendState computeTickTravelBlendState(const EffectTimingContext& timingContext,
                                                                  const uint32_t rateQ5, const bool bounceRefill)
{
    if (rateQ5 == 0U)
    {
        return TravelBlendState{};
    }

    if (!bounceRefill)
    {
        return TravelBlendState{computeTickCyclePhaseU16(timingContext, rateQ5)};
    }

    // Bounce: first half of U16 domain is forward sweep, second half is backward sweep.
    const uint16_t fullPhase = computeTickCyclePhaseU16(timingContext, rateQ5);
    const uint16_t halfPhase = fullPhase <= 32767U ? fullPhase : static_cast<uint16_t>(65535U - fullPhase);
    return TravelBlendState{scaleClosedRatioToU16(halfPhase, 32767U)};
}

} // namespace PicoLED::Render::EffectsHelper
