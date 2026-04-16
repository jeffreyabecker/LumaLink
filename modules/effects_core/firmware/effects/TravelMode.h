#pragma once

#include <array>
#include <cstdint>

#include <LumaLinkJson.h>

namespace lumalink::render::effects_helper
{
enum class TravelMode : uint8_t
{
    OneWayReset,
    BounceRefill,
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