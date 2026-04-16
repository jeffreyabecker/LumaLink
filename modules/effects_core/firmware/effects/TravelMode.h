#pragma once

#include <cstdint>
#include <string_view>
#include <utility>

#include <LumaLinkJson.h>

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

struct TravelModeCodec: lumalink::json::enum_codec<TravelModeCodec, TravelMode>
{
       static constexpr std::array<json::traits::enum_mapping_entry<TravelMode>, 2> values{{
        {"one_way_reset", TravelMode::OneWayReset},
        {"bounce_refill", TravelMode::BounceRefill},
    }};
};
using TravelModeSpec = json::spec::enum_string<TravelModeCodec>;

} // namespace lumalink::render::effects_helper