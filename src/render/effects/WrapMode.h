#pragma once
#include "render/effects/EnumParserHelper.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/RuntimePaletteTypes.h"
#include "render/effects/BackgroundMode.h"
namespace PicoLED::Render::EffectsHelper
{
inline constexpr std::string_view WrapModeClamp = "clamp";
inline constexpr std::string_view WrapModeCircular = "circular";
inline constexpr std::string_view WrapModeMirror = "mirror";
inline constexpr std::string_view WrapModeHoldFirst = "hold_first";
inline constexpr std::string_view WrapModeHoldLast = "hold_last";
inline constexpr std::string_view WrapModeBlackout = "blackout";

inline constexpr std::pair<std::string_view, lw::colors::palettes::WrapMode> WrapModeMapping[] = {
    {WrapModeClamp, lw::colors::palettes::WrapMode::Clamp},
    {WrapModeCircular, lw::colors::palettes::WrapMode::Circular},
    {WrapModeMirror, lw::colors::palettes::WrapMode::Mirror},
    {WrapModeHoldFirst, lw::colors::palettes::WrapMode::HoldFirst},
    {WrapModeHoldLast, lw::colors::palettes::WrapMode::HoldLast},
    {WrapModeBlackout, lw::colors::palettes::WrapMode::Blackout},
};

[[nodiscard]] inline lw::colors::palettes::WrapMode parseWrapMode(const std::string_view value)
{
    return parseEnumValue<lw::colors::palettes::WrapMode>(
        value, std::span<const std::pair<std::string_view, lw::colors::palettes::WrapMode>>(WrapModeMapping),
        lw::colors::palettes::WrapMode::Circular);
}

} // namespace PicoLED::Render::EffectsHelper
