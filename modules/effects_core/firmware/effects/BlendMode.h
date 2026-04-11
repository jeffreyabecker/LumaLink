#pragma once

#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/BackgroundMode.h"
#include "modules/effects_core/firmware/effects/EnumParserHelper.h"
#include "render/BaseEffect.h"
#include "render/PaletteDomainCompat.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink::render::effects_helper
{
inline constexpr std::string_view BlendModeLinear = "linear";
inline constexpr std::string_view BlendModeNearest = "nearest";
inline constexpr std::string_view BlendModeStep = "step";
inline constexpr std::string_view BlendModeHoldMidpoint = "hold_midpoint";
inline constexpr std::string_view BlendModeSmoothstep = "smoothstep";
inline constexpr std::string_view BlendModeCubic = "cubic";
inline constexpr std::string_view BlendModeCosine = "cosine";
inline constexpr std::string_view BlendModeGammaLinear = "gamma_linear";
inline constexpr std::string_view BlendModeDitheredLinear = "dithered_linear";

inline constexpr std::pair<std::string_view, lw::colors::palettes::BlendMode> BlendModeMapping[] = {
    {BlendModeLinear, lw::colors::palettes::BlendMode::Linear},
    {BlendModeNearest, lw::colors::palettes::BlendMode::Nearest},
    {BlendModeStep, lw::colors::palettes::BlendMode::Step},
    {BlendModeHoldMidpoint, lw::colors::palettes::BlendMode::HoldMidpoint},
    {BlendModeSmoothstep, lw::colors::palettes::BlendMode::Smoothstep},
    {BlendModeCubic, lw::colors::palettes::BlendMode::Cubic},
    {BlendModeCosine, lw::colors::palettes::BlendMode::Cosine},
    {BlendModeGammaLinear, lw::colors::palettes::BlendMode::GammaLinear},
    {BlendModeDitheredLinear, lw::colors::palettes::BlendMode::DitheredLinear},
};

} // namespace lumalink::render::effects_helper