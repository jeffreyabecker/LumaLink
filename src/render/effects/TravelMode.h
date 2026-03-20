#pragma once
#include "render/effects/EnumParserHelper.h"
#include <cstdint>

namespace PicoLED::Render::EffectsHelper
{
inline constexpr std::string_view TravelModeOneWayReset = "one_way_reset";
inline constexpr std::string_view TravelModeBounceRefill = "bounce_refill";

enum class TravelMode : uint8_t
{
    OneWayReset,
    BounceRefill,
};

[[nodiscard]] inline TravelMode parseTravelMode(const std::string_view value)
{
    static constexpr std::pair<std::string_view, TravelMode> mapping[] = {
        {TravelModeOneWayReset, TravelMode::OneWayReset},
        {TravelModeBounceRefill, TravelMode::BounceRefill},
    };

    return parseEnumValue<TravelMode>(value, mapping, TravelMode::OneWayReset);
}

} // namespace PicoLED::Render::EffectsHelper
