#pragma once

#include <stdint.h>

namespace PicoLED
{

/// Color channel ordering for LED strips.
///
/// RGB-only orders (0–5) cover 3-channel addressable strips.
/// RGBW orders (6–29) cover 4-channel strips (e.g. SK6812).
/// The W suffix indicates the position of the white channel.
enum class ColorOrder : uint8_t
{
    // ─── RGB (3-channel) ───────────────────────────────
    GRB  = 0,
    RGB  = 1,
    BRG  = 2,
    RBG  = 3,
    BGR  = 4,
    GBR  = 5,

    // ─── RGBW (4-channel) ──────────────────────────────
    WRGB = 6,
    WRBG = 7,
    WGBR = 8,
    WGRB = 9,
    WBGR = 10,
    WBRG = 11,
    RWGB = 12,
    RWBG = 13,
    GWBR = 14,
    GWRB = 15,
    BWGR = 16,
    BWRG = 17,
    RGWB = 18,
    RBWG = 19,
    GBWR = 20,
    GRWB = 21,
    BGWR = 22,
    BRWG = 23,
    RGBW = 24,
    RBGW = 25,
    GBRW = 26,
    GRBW = 27,
    BGRW = 28,
    BRGW = 29,
};

/// Number of defined color orders.
static constexpr uint8_t ColorOrderCount = 30;

/// True if the color order includes a white channel.
[[nodiscard]] constexpr bool colorOrderHasWhite(ColorOrder order)
{
    return static_cast<uint8_t>(order) >= 6;
}

/// Human-readable label for a color order value.
[[nodiscard]] constexpr const char* colorOrderName(ColorOrder order)
{
    switch (order)
    {
        case ColorOrder::GRB:  return "GRB";
        case ColorOrder::RGB:  return "RGB";
        case ColorOrder::BRG:  return "BRG";
        case ColorOrder::RBG:  return "RBG";
        case ColorOrder::BGR:  return "BGR";
        case ColorOrder::GBR:  return "GBR";
        case ColorOrder::WRGB: return "WRGB";
        case ColorOrder::WRBG: return "WRBG";
        case ColorOrder::WGBR: return "WGBR";
        case ColorOrder::WGRB: return "WGRB";
        case ColorOrder::WBGR: return "WBGR";
        case ColorOrder::WBRG: return "WBRG";
        case ColorOrder::RWGB: return "RWGB";
        case ColorOrder::RWBG: return "RWBG";
        case ColorOrder::GWBR: return "GWBR";
        case ColorOrder::GWRB: return "GWRB";
        case ColorOrder::BWGR: return "BWGR";
        case ColorOrder::BWRG: return "BWRG";
        case ColorOrder::RGWB: return "RGWB";
        case ColorOrder::RBWG: return "RBWG";
        case ColorOrder::GBWR: return "GBWR";
        case ColorOrder::GRWB: return "GRWB";
        case ColorOrder::BGWR: return "BGWR";
        case ColorOrder::BRWG: return "BRWG";
        case ColorOrder::RGBW: return "RGBW";
        case ColorOrder::RBGW: return "RBGW";
        case ColorOrder::GBRW: return "GBRW";
        case ColorOrder::GRBW: return "GRBW";
        case ColorOrder::BGRW: return "BGRW";
        case ColorOrder::BRGW: return "BRGW";
    }
    return "GRB";
}

} // namespace PicoLED
