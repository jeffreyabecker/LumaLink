#pragma once

#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"

namespace lumalink::render::effects_helper
{
inline constexpr std::pair<std::string_view, lw::colors::palettes::BlendMode> BlendModeMapping[] = {
    {"linear", lw::colors::palettes::BlendMode::Linear},
    {"nearest", lw::colors::palettes::BlendMode::Nearest},
    {"step", lw::colors::palettes::BlendMode::Step},
    {"hold_midpoint", lw::colors::palettes::BlendMode::HoldMidpoint},
    {"smoothstep", lw::colors::palettes::BlendMode::Smoothstep},
    {"cubic", lw::colors::palettes::BlendMode::Cubic},
    {"cosine", lw::colors::palettes::BlendMode::Cosine},
    {"gamma_linear", lw::colors::palettes::BlendMode::GammaLinear},
    {"dithered_linear", lw::colors::palettes::BlendMode::DitheredLinear},
};


} // namespace lumalink::render::effects_helper