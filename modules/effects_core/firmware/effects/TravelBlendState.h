#pragma once

#include <cstdint>

#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "render/BaseEffect.h"

namespace lumalink::effects
{
struct TravelBlendState
{
    uint16_t seamPosition = 65535U;
};

inline TravelBlendState computeTickTravelBlendState(const render::EffectRenderingContext& timingContext,
                                                    const rendering_rate_t rate, const bool bounceRefill)
{
    if (rate.isZero())
    {
        return TravelBlendState{};
    }

    if (!bounceRefill)
    {
        return TravelBlendState{computeTickCyclePhaseU16(timingContext, rate)};
    }

    const uint16_t fullPhase = computeTickCyclePhaseU16(timingContext, rate);
    const uint16_t halfPhase = fullPhase <= 32767U ? fullPhase : static_cast<uint16_t>(65535U - fullPhase);
    return TravelBlendState{scaleClosedRatioToU16(halfPhase, 32767U)};
}

} // namespace lumalink::effects