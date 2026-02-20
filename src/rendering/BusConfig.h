#pragma once

#include <array>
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
        Addressable,
        PWM,
        OnOff,
        DDP,
        LOGGER,     // Internal-only bus type for logging pixel data to Serial
    };

    [[nodiscard]] constexpr bool busHasRgb(BusType type)
    {
        switch (type)
        {
        case BusType::Addressable:
        case BusType::PWM:
        case BusType::DDP:
            return true;

        case BusType::OnOff:
        case BusType::LOGGER:
        default:
            return false;
        }
    }

    [[nodiscard]] constexpr uint8_t busWhiteChannels([[maybe_unused]] BusType type)
    {
        return 0;
    }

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
    using ParamPinNumber = uint8_t;                     ///< GPIO pin number (0-29 on RP2040).
    using ParamPins_2 = std::array<ParamPinNumber, 2>; ///< Two GPIO pin numbers for dual-pin buses (e.g. APA102).
    using ParamPins_3 = std::array<ParamPinNumber, 3>; ///< Three GPIO pin numbers for triple-pin buses (eg: PWM_RGB).
    using ParamPins_4 = std::array<ParamPinNumber, 4>; ///< Four GPIO pin numbers for quad-pin buses (eg: PWM_RGBW).
    using ParamPins_5 = std::array<ParamPinNumber, 5>; ///< Five GPIO pin numbers for quint-pin buses (eg: PWM_RGBCCT).

    /// A single parameter value — exactly one of the supported primitive types.
    using ParamValue = std::variant<ParamBool, ParamUInt8, ParamInt16, ParamUInt16, ParamInt32, ParamUInt32, ParamFloat, ParamString, ParamPins_2, ParamPins_3, ParamPins_4, ParamPins_5>;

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
        inline constexpr const char *ColorOrder = "colorOrder";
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
        BusType type = BusType::Addressable;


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


} // namespace PicoLED
