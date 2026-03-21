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

inline constexpr std::pair<std::string_view, TravelMode> TravelModeMapping[] = {
    {TravelModeOneWayReset, TravelMode::OneWayReset},
    {TravelModeBounceRefill, TravelMode::BounceRefill},
};

[[nodiscard]] inline TravelMode parseTravelMode(const std::string_view value)
{
    return parseEnumValue<TravelMode>(value, std::span<const std::pair<std::string_view, TravelMode>>(TravelModeMapping),
                                      TravelMode::OneWayReset);
}

} // namespace PicoLED::Render::EffectsHelper
