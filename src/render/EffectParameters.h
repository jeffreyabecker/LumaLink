#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "render/RenderTiming.h"

namespace LumaLink::Render
{

struct EffectRenderingContext
{
    // Deterministic per-segment render sequence counter.
    uint32_t renderSequence = 0U;

    // Effect-facing render position in fixed ticks.
    uint32_t tickIndex = 0U;

    // Number of ticks elapsed since the previous completed render.
    uint32_t tickDelta = 0U;

    // Target duration of one render tick in milliseconds.
    uint32_t millisecondsPerTick = RenderTickPeriodMs;
};
using EffectParameterValue = std::variant<int32_t, float, bool, std::string>;
using EffectParameterSet = std::span<std::pair<std::string_view, EffectParameterValue>>;

} // namespace LumaLink::Render
