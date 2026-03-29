#pragma once

#include <cstdint>

namespace PicoLED::Render
{

#ifndef PICOLED_RENDER_TICK_PERIOD_MS
#define PICOLED_RENDER_TICK_PERIOD_MS (33U)
#endif
static constexpr uint32_t RenderTickPeriodMs = PICOLED_RENDER_TICK_PERIOD_MS;

} // namespace PicoLED::Render
