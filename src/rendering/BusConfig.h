#pragma once

#include <string_view>
#include <utility>
#include <variant>
#include <vector>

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

    // ─── Parameter value type aliases ──────────────────────────────────────────
    // Extend ParamValue and these aliases when new parameter types are needed.

    using ParamBool = bool;
    using ParamUInt8 = uint8_t;
    using ParamInt16 = int16_t;
    using ParamUInt16 = uint16_t;
    using ParamInt32 = int32_t;
    using ParamUInt32 = uint32_t;
    using ParamFloat = float;
    using ParamString = String;            ///< Arduino String — owns its storage; safe to copy into BusConfig.
    using ParamPinNumber = uint8_t;        ///< GPIO pin number (0-29 on RP2040).
    using ParamPins_2 = ParamPinNumber[2]; ///< Two GPIO pin numbers for dual-pin buses (e.g. APA102).
    using ParamPins_3 = ParamPinNumber[3]; ///< Three GPIO pin numbers for triple-pin buses (eg: PWM_RGB).
    using ParamPins_4 = ParamPinNumber[4]; ///< Four GPIO pin numbers for quad-pin buses (eg: PWM_RGBW).
    using ParamPins_5 = ParamPinNumber[5]; ///< Five GPIO pin numbers for quint-pin buses (eg: PWM_RGBCCT).

    /// A single parameter value — exactly one of the supported primitive types.
    using ParamValue = std::variant<ParamBool, ParamUInt8, ParamInt16, ParamUInt16, ParamInt32, ParamUInt32, ParamFloat, ParamString, ParamPinNumber, ParamPins_2, ParamPins_3, ParamPins_4, ParamPins_5>;

    /// A key/value parameter entry.
    /// The key is std::string_view over a constexpr const char* literal (use BusParam::* constants).
    /// The value owns its storage (ParamString is Arduino String, not a view).
    using ParamEntry = std::pair<std::string_view, ParamValue>;

    /// Ordered list of bus parameters.
    using ParamList = std::vector<ParamEntry>;

    // ─── Well-known parameter key constants ────────────────────────────────────
    namespace BusParam
    {
        inline constexpr const char *Length = "length";
        inline constexpr const char *Reversed = "reversed";
        inline constexpr const char *Pin = "pin";
        inline constexpr const char *Pins = "pins";       // For multi-pin buses (e.g. APA102)
        inline constexpr const char *PioUnit = "pioUnit"; // For PIO-based digital buses (0 or 1)
        inline constexpr const char *InvertedOutput = "invertedOutput"; // some hardware configurations might introduce a logical inversion, this allows compensation by inverting the output signal
        inline constexpr const char *FrequencyKHz = "frequencyKHz";
        inline constexpr const char *MilliAmpsPerPixel = "milliAmpsPerPixel";
        inline constexpr const char *InvertGamma = "invertGamma";
        inline constexpr const char *GammaMethod = "gammaMethod";
    } // namespace BusParam

    /// Configuration for a single hardware LED bus.
    /// Stored in config JSON and used by RenderingController to create buses.
    ///
    /// Type-specific options (pin numbers, frequency, power limits, etc.) are
    /// stored as a ParamList of key/value pairs.  Use BusParam key constants and
    /// getParameterValue<T>() for type-safe access with a default fallback.
    struct BusConfig
    {
        BusConfig() = default;
        BusConfig(const BusConfig &) = default;
        BusConfig &operator=(const BusConfig &) = default;
        BusConfig(BusConfig &&) = default;
        BusConfig &operator=(BusConfig &&) = default;

        // ─── Identity ──────────────────────────────────────────
        String key;

        // ─── Hardware ──────────────────────────────────────────
        BusType type = BusType::WS2812;
        ColorOrder colorOrder = ColorOrder::GRB;

        /// Type-specific bus parameters (pin assignments, length, frequency, etc.).
        /// Keys must be constexpr const char* with static lifetime (use BusParam::*).
        ParamList parameters;

        /// Look up a typed parameter by key.  Returns defaultValue if absent or
        /// if the stored type does not match T.
        template <typename T>
        [[nodiscard]] T getParameterValue(std::string_view paramKey, T defaultValue) const
        {
            for (const auto &[k, v] : parameters)
            {
                if (k == paramKey)
                {
                    if (const auto *val = std::get_if<T>(&v))
                    {
                        return *val;
                    }
                    return defaultValue;
                }
            }
            return defaultValue;
        }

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
