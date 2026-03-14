#pragma once

#include <cstdint>

#include "modules/effects_core/TransitionFillEffect.h"

namespace PicoLED::Render
{

// One-way travelling boundary that reveals the selected background mode after
// the seam passes. The shared parameters behave as follows:
// - travel_time_ms: duration of the wipe from start to end
// - edge_softness: softness of the wipe boundary
// - background_mode: field left behind after the wipe passes
class WipeEffect : public TransitionFillEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x57495045u;

    explicit WipeEffect(const uint32_t defaultFrameDelayMs = 16)
        : TransitionFillEffect(false, EffectsHelper::BackgroundMode::Black, defaultFrameDelayMs)
    {
    }

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }
};

} // namespace PicoLED::Render