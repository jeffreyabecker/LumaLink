#pragma once

#include <cstdint>

#include "modules/effects_core/TransitionFillEffect.h"

namespace PicoLED::Render
{

// Travelling boundary that reaches the end of the segment and then sweeps back.
// The shared parameters behave as follows:
// - travel_time_ms: duration of each leg of the sweep
// - edge_softness: softness of the moving boundary
// - background_mode: field restored as the sweep returns
class SweepEffect : public TransitionFillEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x53574550u;

    explicit SweepEffect(const uint32_t defaultFrameDelayMs = 16)
        : TransitionFillEffect(true, EffectsHelper::BackgroundMode::Fill, defaultFrameDelayMs)
    {
    }

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }
};

} // namespace PicoLED::Render