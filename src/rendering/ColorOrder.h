#pragma once

#include <stdint.h>
#include <string_view>

namespace PicoLED
{

/// Color channel ordering for LED strips.
///
/// Values match 1:1 with NeoPixelBus Feature classes.
/// RGB-only orders (0–5) map to Neo*Feature  (3-channel).
/// RGBW orders    (6–12) map to Neo*wFeature (4-channel).
enum class ColorOrder : uint8_t
{
    // ─── RGB (3-channel) ─── NeoPixelBus Feature ───────
    GRB  = 0,  // NeoGrbFeature
    RGB  = 1,  // NeoRgbFeature
    BRG  = 2,  // NeoBrgFeature
    RBG  = 3,  // NeoRbgFeature
    BGR  = 4,  // NeoBgrFeature
    GBR  = 5,  // NeoGbrFeature

    // ─── RGBW (4-channel) ── NeoPixelBus Feature ───────
    GRBW = 6,  // NeoGrbwFeature
    RGBW = 7,  // NeoRgbwFeature
    BRGW = 8,  // NeoBrgwFeature
    RBGW = 9,  // NeoRbgwFeature
    BGRW = 10, // NeoBgrwFeature
    GBRW = 11, // NeoGbrwFeature
    WRGB = 12, // NeoWrgbFeature
};

/// Number of defined color orders.
static constexpr uint8_t ColorOrderCount = 13;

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
        case ColorOrder::GRBW: return "GRBW";
        case ColorOrder::RGBW: return "RGBW";
        case ColorOrder::BRGW: return "BRGW";
        case ColorOrder::RBGW: return "RBGW";
        case ColorOrder::BGRW: return "BGRW";
        case ColorOrder::GBRW: return "GBRW";
        case ColorOrder::WRGB: return "WRGB";
    }
    return "GRB";
}

[[nodiscard]] constexpr char colorOrderAsciiUpper(char character)
{
    if (character >= 'a' && character <= 'z')
    {
        return static_cast<char>(character - ('a' - 'A'));
    }

    return character;
}

[[nodiscard]] constexpr bool colorOrderAsciiEqualsIgnoreCase(std::string_view left, std::string_view right)
{
    if (left.size() != right.size())
    {
        return false;
    }

    for (size_t index = 0; index < left.size(); ++index)
    {
        if (colorOrderAsciiUpper(left[index]) != colorOrderAsciiUpper(right[index]))
        {
            return false;
        }
    }

    return true;
}

/// Parses a color order name (for example: "GRB", "rgbw").
/// Returns fallback when the input is not recognized.
[[nodiscard]] constexpr ColorOrder parseColorOrder(std::string_view value, ColorOrder fallback = ColorOrder::GRB)
{
    if (colorOrderAsciiEqualsIgnoreCase(value, "GRB"))
    {
        return ColorOrder::GRB;
    }

    if (colorOrderAsciiEqualsIgnoreCase(value, "RGB"))
    {
        return ColorOrder::RGB;
    }

    if (colorOrderAsciiEqualsIgnoreCase(value, "BRG"))
    {
        return ColorOrder::BRG;
    }

    if (colorOrderAsciiEqualsIgnoreCase(value, "RBG"))
    {
        return ColorOrder::RBG;
    }

    if (colorOrderAsciiEqualsIgnoreCase(value, "BGR"))
    {
        return ColorOrder::BGR;
    }

    if (colorOrderAsciiEqualsIgnoreCase(value, "GBR"))
    {
        return ColorOrder::GBR;
    }

    if (colorOrderAsciiEqualsIgnoreCase(value, "GRBW"))
    {
        return ColorOrder::GRBW;
    }

    if (colorOrderAsciiEqualsIgnoreCase(value, "RGBW"))
    {
        return ColorOrder::RGBW;
    }

    if (colorOrderAsciiEqualsIgnoreCase(value, "BRGW"))
    {
        return ColorOrder::BRGW;
    }

    if (colorOrderAsciiEqualsIgnoreCase(value, "RBGW"))
    {
        return ColorOrder::RBGW;
    }

    if (colorOrderAsciiEqualsIgnoreCase(value, "BGRW"))
    {
        return ColorOrder::BGRW;
    }

    if (colorOrderAsciiEqualsIgnoreCase(value, "GBRW"))
    {
        return ColorOrder::GBRW;
    }

    if (colorOrderAsciiEqualsIgnoreCase(value, "WRGB"))
    {
        return ColorOrder::WRGB;
    }

    return fallback;
}

} // namespace PicoLED
