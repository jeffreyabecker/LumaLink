#pragma once
// Included inside PicoLED::Render::EffectsHelper namespace by EffectsHelper.h
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/RuntimePaletteTypes.h"
#include "render/effects/EnumParserHelper.h"
namespace PicoLED::Render::EffectsHelper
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

[[nodiscard]] inline BackgroundMode parseBackgroundMode(const std::string_view value)
{
    static constexpr std::pair<std::string_view, BackgroundMode> mapping[] = {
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
    return parseEnumValue(value, std::span<const std::pair<std::string_view, BackgroundMode>>(mapping),
                          BackgroundMode::Fill);
}

} // namespace PicoLED::Render::EffectsHelper