#pragma once

#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"

namespace lumalink::render::effects_helper
{
inline constexpr std::pair<std::string_view, lw::colors::palettes::WrapMode> WrapModeMapping[] = {
    {"clamp", lw::colors::palettes::WrapMode::Clamp},
    {"circular", lw::colors::palettes::WrapMode::Circular},
    {"mirror", lw::colors::palettes::WrapMode::Mirror},
    {"hold_first", lw::colors::palettes::WrapMode::HoldFirst},
    {"hold_last", lw::colors::palettes::WrapMode::HoldLast},
    {"blackout", lw::colors::palettes::WrapMode::Blackout},
};




} // namespace lumalink::render::effects_helper