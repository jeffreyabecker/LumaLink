#pragma once

#include <Arduino.h>
#include <stdint.h>

#include "rendering/ColorOrder.h"

namespace PicoLED
{
    
    /// Hardware bus type identifier.
    enum class BusType : uint8_t
    {
        WS2812,
        SK6812,
        WS2811,
        WS2813,
        APA102,     // SPI-based (2-pin)
        PWM_RGB,    // Analog output
        PWM_RGBW,   // Analog output with separate white channel
        PWM_RGBCCT, // Analog output with separate warm/cool white channels
        PWM_WHITE,  // Analog output for single-channel white strips
        PWM_CCT,
        OnOff,      // Simple relay
        DDP_RGB,    // Testing / network output
        DDP_RGBW,   // Testing / network output with white channel
        DDP_RGBCCT, // Testing / network output with warm/cool white channels
        LOGGER,     // Internal-only bus type for logging pixel data to Serial
    };

    /// Configuration for a single hardware LED bus.
    /// Stored in config JSON and used by RenderingController to create buses.
    struct BusConfig
    {
        // ─── Identity ──────────────────────────────────────────
        String key;

        // ─── Hardware ──────────────────────────────────────────
        BusType type = BusType::WS2812;
        uint8_t pins[5] = {16, 255, 255, 255, 255}; // Up to 5 output pins (e.g. PWM_RGBCCT). 255 = unused.
        uint16_t length = 60;
        ColorOrder colorOrder = ColorOrder::GRB;
        uint16_t frequencyKHz = 800; // Relevant for SPI-based chips
        bool reversed = false;

        // ─── Power ─────────────────────────────────────────────
        uint32_t milliAmpsPerPixel = 0; // milliwatts consumed per pixel at all cha

        bool operator==(const BusConfig &) const = default;
        bool operator!=(const BusConfig &) const = default;
    };

    /// True if the bus type uses addressable (digital) LEDs.
    [[nodiscard]] constexpr bool isAddressableBus(BusType type)
    {
        switch (type)
        {
        case BusType::WS2812:
        case BusType::SK6812:
        case BusType::WS2811:
        case BusType::WS2813:
        case BusType::APA102:
            return true;
        default:
            return false;
        }
    }

    /// Number of white channels the bus type carries (0, 1, or 2).
    [[nodiscard]] constexpr uint8_t busWhiteChannels(BusType type)
    {
        switch (type)
        {
        case BusType::SK6812:
            return 1;
        case BusType::PWM_RGBW:
            return 1;
        case BusType::PWM_RGBCCT:
            return 2;
        case BusType::DDP_RGBW:
            return 1;
        case BusType::DDP_RGBCCT:
            return 2;
        case BusType::LOGGER:
            return 2; // Log RGBWW colors
        case BusType::PWM_WHITE:
            return 1;
        case BusType::PWM_CCT:
            return 2;

        default:
            return 0;
        }
    }

    /// True if the bus type has RGB channels.
    [[nodiscard]] constexpr bool busHasRgb(BusType type)
    {
        switch (type)
        {
        case BusType::WS2812:
        case BusType::SK6812:
        case BusType::WS2811:
        case BusType::WS2813:
        case BusType::APA102:
        case BusType::PWM_RGB:
        case BusType::PWM_RGBW:
        case BusType::PWM_RGBCCT:
        case BusType::DDP_RGB:
        case BusType::DDP_RGBW:
        case BusType::DDP_RGBCCT:
            return true;
        case BusType::PWM_WHITE:
        case BusType::PWM_CCT:
        default:
            return false;
        }
    }

} // namespace PicoLED
