#pragma once
#include "render/effects/EnumParserHelper.h"
#include <cstdint>

namespace lumalink::render::effects_helper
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

} // namespace lumalink::render::effects_helper
