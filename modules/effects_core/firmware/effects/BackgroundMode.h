#pragma once

#include <cstdint>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"

#include "render/BaseEffect.h"
#include "render/PaletteDomainCompat.h"
#include "render/RuntimePaletteTypes.h"
#include <LumaLinkJson.h>

namespace lumalink::render::effects_helper
{
enum class BackgroundMode : uint8_t
{
    Black,
    White,
    Fill,
    FillComplimentary,
    Brightest,
    Darkest,
    Average,
    BrightestComplimentary,
    DarkestComplimentary,
    AverageComplimentary,
};

inline constexpr std::string_view BackgroundModeBlack = "black";
inline constexpr std::string_view BackgroundModeWhite = "white";
inline constexpr std::string_view BackgroundModeFill = "fill";
inline constexpr std::string_view BackgroundModeFillComplimentary = "fill_complimentary";
inline constexpr std::string_view BackgroundModeBrightest = "brightest";
inline constexpr std::string_view BackgroundModeDarkest = "darkest";
inline constexpr std::string_view BackgroundModeAverage = "average";
inline constexpr std::string_view BackgroundModeBrightestComplimentary = "brightest_complimentary";
inline constexpr std::string_view BackgroundModeDarkestComplimentary = "darkest_complimentary";
inline constexpr std::string_view BackgroundModeAverageComplimentary = "average_complimentary";

struct BackgroundModeCodec: lumalink::json::enum_codec<BackgroundModeCodec, BackgroundMode>
{
       static constexpr std::array<json::traits::enum_mapping_entry<BackgroundMode>, 10> values{{
        {"black",    BackgroundMode::Black},
        {"white",   BackgroundMode::White},
        {"fill", BackgroundMode::Fill},
        {"fill_complimentary", BackgroundMode::FillComplimentary},
        {"brightest", BackgroundMode::Brightest},
        {"darkest", BackgroundMode::Darkest},
        {"average", BackgroundMode::Average},
        {"brightest_complimentary", BackgroundMode::BrightestComplimentary},
        {"darkest_complimentary", BackgroundMode::DarkestComplimentary},
        {"average_complimentary", BackgroundMode::AverageComplimentary},
    }};
};
using BackgroundModeSpec = json::spec::enum_string<BackgroundModeCodec>;

static constexpr std::pair<std::string_view, BackgroundMode> BackgroundModeMapping[] = {
    {BackgroundModeBlack, BackgroundMode::Black},
    {BackgroundModeWhite, BackgroundMode::White},
    {BackgroundModeFill, BackgroundMode::Fill},
    {BackgroundModeFillComplimentary, BackgroundMode::FillComplimentary},
    {BackgroundModeBrightest, BackgroundMode::Brightest},
    {BackgroundModeDarkest, BackgroundMode::Darkest},
    {BackgroundModeAverage, BackgroundMode::Average},
    {BackgroundModeBrightestComplimentary, BackgroundMode::BrightestComplimentary},
    {BackgroundModeDarkestComplimentary, BackgroundMode::DarkestComplimentary},
    {BackgroundModeAverageComplimentary, BackgroundMode::AverageComplimentary},
};

} // namespace lumalink::render::effects_helper