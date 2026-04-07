#pragma once

#include <cstdint>

namespace PicoLED::Render
{

#ifndef LUMALINK_RENDER_TICK_PERIOD_MS
#define LUMALINK_RENDER_TICK_PERIOD_MS (33U)
#endif
static constexpr uint32_t RenderTickPeriodMs = LUMALINK_RENDER_TICK_PERIOD_MS;

} // namespace PicoLED::Render
