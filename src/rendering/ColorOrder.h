#pragma once

#include <stdint.h>

namespace PicoLED
{

/// Color channel ordering for addressable LED strips.
enum class ColorOrder : uint8_t
{
    GRB = 0,
    RGB = 1,
    BRG = 2,
    RBG = 3,
    BGR = 4,
    GBR = 5,
};

/// Number of defined color orders.
static constexpr uint8_t ColorOrderCount = 6;

/// Human-readable label for a color order value.
[[nodiscard]] constexpr const char* colorOrderName(ColorOrder order)
{
    switch (order)
    {
        case ColorOrder::GRB: return "GRB";
        case ColorOrder::RGB: return "RGB";
        case ColorOrder::BRG: return "BRG";
        case ColorOrder::RBG: return "RBG";
        case ColorOrder::BGR: return "BGR";
        case ColorOrder::GBR: return "GBR";
    }
    return "GRB";
}

} // namespace PicoLED
