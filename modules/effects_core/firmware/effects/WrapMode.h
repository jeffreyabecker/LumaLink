#pragma once

#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/BackgroundMode.h"

#include "render/BaseEffect.h"
#include "render/PaletteDomainCompat.h"
#include "render/RuntimePaletteTypes.h"
#include <LumaLinkJson.h>

namespace lumalink::render::effects_helper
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

struct WrapModeCodec : json::enum_codec<WrapModeCodec, lw::colors::palettes::WrapMode> {
    static constexpr std::array<json::traits::enum_mapping_entry<lw::colors::palettes::WrapMode>, 6> values{{
        {"clamp",    lw::colors::palettes::WrapMode::Clamp},
        {"circular", lw::colors::palettes::WrapMode::Circular},
        {"mirror",   lw::colors::palettes::WrapMode::Mirror},
        {"hold_first", lw::colors::palettes::WrapMode::HoldFirst},
        {"hold_last", lw::colors::palettes::WrapMode::HoldLast},
        {"blackout", lw::colors::palettes::WrapMode::Blackout},
    }};
};

using WrapModeSpec = json::spec::enum_string<WrapModeCodec>;


} // namespace lumalink::render::effects_helper