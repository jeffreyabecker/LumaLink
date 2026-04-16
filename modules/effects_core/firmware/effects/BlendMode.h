#pragma once

#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/BackgroundMode.h"
#include <LumaLinkJson.h>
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

struct BlendModeCodec: lumalink::json::enum_codec<BlendModeCodec, lw::colors::palettes::BlendMode>
{
       static constexpr std::array<json::traits::enum_mapping_entry<lw::colors::palettes::BlendMode>, 9> values{{
        {"linear", lw::colors::palettes::BlendMode::Linear},
        {"nearest", lw::colors::palettes::BlendMode::Nearest},
        {"step", lw::colors::palettes::BlendMode::Step},
        {"hold_midpoint", lw::colors::palettes::BlendMode::HoldMidpoint},
        {"smoothstep", lw::colors::palettes::BlendMode::Smoothstep},
        {"cubic", lw::colors::palettes::BlendMode::Cubic},
        {"cosine", lw::colors::palettes::BlendMode::Cosine},
        {"gamma_linear", lw::colors::palettes::BlendMode::GammaLinear},
        {"dithered_linear", lw::colors::palettes::BlendMode::DitheredLinear},
    }};
};
using BlendModeSpec = json::spec::enum_string<BlendModeCodec>;


} // namespace lumalink::render::effects_helper