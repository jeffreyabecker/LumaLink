#pragma once

#include <cstdint>
#include "render/BaseEffect.h"
#include "render/effects/FixedPoint.h"

namespace lumalink::render::effects_helper
{
// All _rate parameters are stored as signed Q10 fixed-point values.
// Sub-unit rates still produce slower phase progression because the shared helpers operate on raw increments.
// Uses uint64_t intermediate to avoid overflow before the right-shift.

struct TravelBlendState
{
    uint16_t seamPosition = 65535U;
};

[[nodiscard]] inline TravelBlendState computeTickTravelBlendState(const EffectRenderingContext& timingContext,
                                                                  const rendering_rate_t rate,
                                                                  const bool bounceRefill)
{
    if (rate.isZero())
    {
        return TravelBlendState{};
    }

    if (!bounceRefill)
    {
        return TravelBlendState{computeTickCyclePhaseU16(timingContext, rate)};
    }

    // Bounce: first half of U16 domain is forward sweep, second half is backward sweep.
    const uint16_t fullPhase = computeTickCyclePhaseU16(timingContext, rate);
    const uint16_t halfPhase = fullPhase <= 32767U ? fullPhase : static_cast<uint16_t>(65535U - fullPhase);
    return TravelBlendState{scaleClosedRatioToU16(halfPhase, 32767U)};
}

} // namespace lumalink::render::effects_helper
