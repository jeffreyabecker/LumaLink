#pragma once

#include <cstdint>

namespace PicoLED::Render
{

struct EffectTimingContext
{
    // Deterministic per-segment render sequence counter.
    uint32_t renderSequence = 0U;

    // Scheduler-owned cadence slot index for this render.
    uint32_t cadenceIndex = 0U;

    // Cadence quantum represented by each cadence slot.
    uint32_t cadenceQuantumMs = 1U;

    // Number of cadence slots elapsed since the previous completed render.
    uint32_t cadenceDelta = 0U;

    // Approximate elapsed milliseconds since the previous completed render.
    uint32_t elapsedMs = 0U;
};

} // namespace PicoLED::Render
