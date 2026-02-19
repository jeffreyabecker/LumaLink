#pragma once

#include <stdint.h>

namespace PicoLED
{

    struct Color
    {
        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
        uint8_t coolWhite = 0;
        uint8_t warmWhite = 0;

        constexpr Color() = default;

        constexpr Color(uint8_t red, uint8_t green, uint8_t blue)
            : r(red), g(green), b(blue), coolWhite(0), warmWhite(0)
        {
        }

        constexpr Color(uint8_t red, uint8_t green, uint8_t blue, uint8_t coolWhiteChannel, uint8_t warmWhiteChannel)
            : r(red), g(green), b(blue), coolWhite(coolWhiteChannel), warmWhite(warmWhiteChannel)
        {
        }

        [[nodiscard]] Color withBrightness(uint8_t brightness) const;
        [[nodiscard]] Color blend(const Color &other, uint8_t amount) const;

        [[nodiscard]] static constexpr Color black()
        {
            return Color(0, 0, 0, 0, 0);
        }

        [[nodiscard]] static constexpr Color white()
        {
            return Color(255, 255, 255, 255, 255);
        }

        [[nodiscard]] static constexpr Color warmWhiteOnly(uint8_t level = 255)
        {
            return Color(0, 0, 0, 0, level);
        }

        [[nodiscard]] static constexpr Color coolWhiteOnly(uint8_t level = 255)
        {
            return Color(0, 0, 0, level, 0);
        }

        [[nodiscard]] static constexpr Color dualWhite(uint8_t coolLevel = 255, uint8_t warmLevel = 255)
        {
            return Color(0, 0, 0, coolLevel, warmLevel);
        }

        bool operator==(const Color &other) const = default;
        bool operator!=(const Color &other) const = default;
    };

} // namespace PicoLED
