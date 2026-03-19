#pragma once

#include <cstdint>

namespace PicoLED::Render
{

struct EffectTimingContext
{
    // Deterministic per-segment render sequence counter.
    uint32_t renderSequence = 0U;

    // Effect-facing render position in fixed cadence ticks.
    uint32_t tickIndex = 0U;

    // Number of cadence ticks elapsed since the previous completed render.
    uint32_t tickDelta = 0U;
};

} // namespace PicoLED::Render
