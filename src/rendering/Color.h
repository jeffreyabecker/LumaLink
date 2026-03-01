#pragma once

#include <span>
#include <stdint.h>

#include "rendering/ColorOrder.h"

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

        template <uint8_t BitDepthPerChannel>
        [[nodiscard]] static constexpr uint8_t bytesPerChannelForBitDepth()
        {
            if constexpr (BitDepthPerChannel == 8)
            {
                return 1u;
            }
            else if constexpr (BitDepthPerChannel == 12 || BitDepthPerChannel == 16)
            {
                return 2u;
            }

            return 0u;
        }

        [[nodiscard]] static constexpr uint8_t channelsForColorOrder(ColorOrder colorOrder)
        {
            return colorOrderHasWhite(colorOrder) ? 4u : 3u;
        }

        template <uint8_t BitDepthPerChannel>
        [[nodiscard]] static constexpr size_t packedSizeForBitDepth(ColorOrder colorOrder)
        {
            return static_cast<size_t>(channelsForColorOrder(colorOrder)) * bytesPerChannelForBitDepth<BitDepthPerChannel>();
        }

        [[nodiscard]] static constexpr size_t packedSize(ColorOrder colorOrder, uint8_t bitDepthPerChannel)
        {
            switch (bitDepthPerChannel)
            {
            case 8:
                return packedSizeForBitDepth<8>(colorOrder);
            case 12:
                return packedSizeForBitDepth<12>(colorOrder);
            case 16:
                return packedSizeForBitDepth<16>(colorOrder);
            default:
                return 0u;
            }
        }

        template <uint8_t BitDepthPerChannel>
        static void writeChannel(std::span<uint8_t> buffer, size_t channelIndex, uint8_t value)
        {
            if constexpr (BitDepthPerChannel == 8)
            {
                buffer[channelIndex] = value;
            }
            else if constexpr (BitDepthPerChannel == 12)
            {
                const uint16_t scaled = static_cast<uint16_t>((static_cast<uint32_t>(value) * 4095u + 127u) / 255u);
                const size_t offset = channelIndex * 2u;
                buffer[offset] = static_cast<uint8_t>((scaled >> 8) & 0xFFu);
                buffer[offset + 1u] = static_cast<uint8_t>(scaled & 0xFFu);
            }
            else if constexpr (BitDepthPerChannel == 16)
            {
                const uint16_t scaled = static_cast<uint16_t>(static_cast<uint16_t>(value) * 257u);
                const size_t offset = channelIndex * 2u;
                buffer[offset] = static_cast<uint8_t>((scaled >> 8) & 0xFFu);
                buffer[offset + 1u] = static_cast<uint8_t>(scaled & 0xFFu);
            }
        }

        template <uint8_t BitDepthPerChannel>
        void pack(std::span<uint8_t> buffer, ColorOrder colorOrder) const
        {
            static_assert(
                BitDepthPerChannel == 8 || BitDepthPerChannel == 12 || BitDepthPerChannel == 16,
                "Supported channel bit depths are 8, 12, and 16");

            if (buffer.size() < packedSizeForBitDepth<BitDepthPerChannel>(colorOrder))
            {
                return;
            }

            switch (colorOrder)
            {
            case ColorOrder::GRB:
                writeChannel<BitDepthPerChannel>(buffer, 0, g);
                writeChannel<BitDepthPerChannel>(buffer, 1, r);
                writeChannel<BitDepthPerChannel>(buffer, 2, b);
                break;
            case ColorOrder::RGB:
                writeChannel<BitDepthPerChannel>(buffer, 0, r);
                writeChannel<BitDepthPerChannel>(buffer, 1, g);
                writeChannel<BitDepthPerChannel>(buffer, 2, b);
                break;
            case ColorOrder::BRG:
                writeChannel<BitDepthPerChannel>(buffer, 0, b);
                writeChannel<BitDepthPerChannel>(buffer, 1, r);
                writeChannel<BitDepthPerChannel>(buffer, 2, g);
                break;
            case ColorOrder::RBG:
                writeChannel<BitDepthPerChannel>(buffer, 0, r);
                writeChannel<BitDepthPerChannel>(buffer, 1, b);
                writeChannel<BitDepthPerChannel>(buffer, 2, g);
                break;
            case ColorOrder::BGR:
                writeChannel<BitDepthPerChannel>(buffer, 0, b);
                writeChannel<BitDepthPerChannel>(buffer, 1, g);
                writeChannel<BitDepthPerChannel>(buffer, 2, r);
                break;
            case ColorOrder::GBR:
                writeChannel<BitDepthPerChannel>(buffer, 0, g);
                writeChannel<BitDepthPerChannel>(buffer, 1, b);
                writeChannel<BitDepthPerChannel>(buffer, 2, r);
                break;
            case ColorOrder::GRBW:
                writeChannel<BitDepthPerChannel>(buffer, 0, g);
                writeChannel<BitDepthPerChannel>(buffer, 1, r);
                writeChannel<BitDepthPerChannel>(buffer, 2, b);
                writeChannel<BitDepthPerChannel>(buffer, 3, coolWhite); // NeoGrbwFeature maps white to cool white channel
                break;
            case ColorOrder::RGBW:
                writeChannel<BitDepthPerChannel>(buffer, 0, r);
                writeChannel<BitDepthPerChannel>(buffer, 1, g);
                writeChannel<BitDepthPerChannel>(buffer, 2, b);
                writeChannel<BitDepthPerChannel>(buffer, 3, coolWhite); // NeoRgbwFeature maps white to cool white channel
                break;
            case ColorOrder::BRGW:
                writeChannel<BitDepthPerChannel>(buffer, 0, b);
                writeChannel<BitDepthPerChannel>(buffer, 1, r);
                writeChannel<BitDepthPerChannel>(buffer, 2, g);
                writeChannel<BitDepthPerChannel>(buffer, 3, coolWhite); // NeoBrgwFeature maps white to cool white channel
                break;
            case ColorOrder::RBGW:
                writeChannel<BitDepthPerChannel>(buffer, 0, r);
                writeChannel<BitDepthPerChannel>(buffer, 1, b);
                writeChannel<BitDepthPerChannel>(buffer, 2, g);
                writeChannel<BitDepthPerChannel>(buffer, 3, coolWhite); // NeoRbgwFeature maps white to cool white channel
                break;
            case ColorOrder::BGRW:
                writeChannel<BitDepthPerChannel>(buffer, 0, b);
                writeChannel<BitDepthPerChannel>(buffer, 1, g);
                writeChannel<BitDepthPerChannel>(buffer, 2, r);
                writeChannel<BitDepthPerChannel>(buffer, 3, coolWhite); // NeoBgrwFeature maps white to cool white channel
                break;
            case ColorOrder::GBRW:
                writeChannel<BitDepthPerChannel>(buffer, 0, g);
                writeChannel<BitDepthPerChannel>(buffer, 1, b);
                writeChannel<BitDepthPerChannel>(buffer, 2, r);
                writeChannel<BitDepthPerChannel>(buffer, 3, coolWhite); // NeoGbrwFeature maps white to cool white channel
                break;
            case ColorOrder::WRGB:
                writeChannel<BitDepthPerChannel>(buffer, 0, coolWhite);
                writeChannel<BitDepthPerChannel>(buffer, 1, r);
                writeChannel<BitDepthPerChannel>(buffer, 2, g);
                writeChannel<BitDepthPerChannel>(buffer, 3, b);
                break;
            }
        }



        bool operator==(const Color &other) const = default;
        bool operator!=(const Color &other) const = default;
    };

} // namespace PicoLED
