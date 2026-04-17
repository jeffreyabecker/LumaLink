#pragma once

#include <array>
#include <cstdint>

#include <LumaLinkJson.h>

namespace lumalink::effects
{
enum class TravelMode : uint8_t
{
    OneWayReset,
    BounceRefill,
};

using TravelModeSpec = lumalink::json::spec::enum_string<
    TravelMode, lumalink::json::spec::enum_values<
                    lumalink::json::spec::enum_value<TravelMode::OneWayReset, "one_way_reset",
                                                     lumalink::json::schema_meta::title<"One Way Reset">>,
                    lumalink::json::spec::enum_value<TravelMode::BounceRefill, "bounce_refill",
                                                     lumalink::json::schema_meta::title<"Bounce Refill">>>>;

} // namespace lumalink::effects