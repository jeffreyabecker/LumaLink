#include "rendering/Color.h"

namespace PicoLED
{

    namespace
    {

        static uint8_t blendChannel(uint8_t lhs, uint8_t rhs, uint8_t amount)
        {
            const uint16_t keep = static_cast<uint16_t>(255 - amount);
            const uint16_t mix = static_cast<uint16_t>(amount);
            const uint16_t value = static_cast<uint16_t>((static_cast<uint16_t>(lhs) * keep) + (static_cast<uint16_t>(rhs) * mix));
            return static_cast<uint8_t>(value / 255);
        }

        static uint8_t scaleChannel(uint8_t value, uint8_t brightness)
        {
            return static_cast<uint8_t>((static_cast<uint16_t>(value) * static_cast<uint16_t>(brightness)) / 255);
        }

    } // namespace

    Color Color::withBrightness(uint8_t brightness) const
    {
        return Color(
            scaleChannel(r, brightness),
            scaleChannel(g, brightness),
            scaleChannel(b, brightness),
            scaleChannel(coolWhite, brightness),
            scaleChannel(warmWhite, brightness));
    }

    Color Color::blend(const Color &other, uint8_t amount) const
    {
        return Color(
            blendChannel(r, other.r, amount),
            blendChannel(g, other.g, amount),
            blendChannel(b, other.b, amount),
            blendChannel(coolWhite, other.coolWhite, amount),
            blendChannel(warmWhite, other.warmWhite, amount));
    }

} // namespace PicoLED
