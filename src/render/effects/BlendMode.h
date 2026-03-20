#pragma once
#include "render/effects/EnumParserHelper.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/RuntimePaletteTypes.h"
#include "render/effects/BackgroundMode.h"
namespace PicoLED::Render::EffectsHelper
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

[[nodiscard]] inline lw::colors::palettes::BlendMode parseBlendMode(const std::string_view value)
{
    static constexpr std::pair<std::string_view, lw::colors::palettes::BlendMode> mapping[] = {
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

    return parseEnumValue<lw::colors::palettes::BlendMode>(value, mapping, lw::colors::palettes::BlendMode::Linear);
}

} // namespace PicoLED::Render::EffectsHelper
