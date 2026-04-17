#pragma once

#include <array>
#include <cstdint>
#include <LumaLinkJson.h>

namespace lumalink::effects
{
enum class BackgroundMode : uint8_t
{
    Black,
    White,
    Fill,
    FillComplimentary,
    Brightest,
    Darkest,
    Average,
    BrightestComplimentary,
    DarkestComplimentary,
    AverageComplimentary,
};

using BackgroundModeSpec = lumalink::json::spec::enum_string<
    BackgroundMode,
    lumalink::json::spec::enum_values<
        lumalink::json::spec::enum_value<BackgroundMode::Black, "black", lumalink::json::schema_meta::title<"Black">>,
        lumalink::json::spec::enum_value<BackgroundMode::White, "white", lumalink::json::schema_meta::title<"White">>,
        lumalink::json::spec::enum_value<BackgroundMode::Fill, "fill", lumalink::json::schema_meta::title<"Fill">>,
        lumalink::json::spec::enum_value<BackgroundMode::FillComplimentary, "fill_complimentary",
                                         lumalink::json::schema_meta::title<"Fill Complimentary">>,
        lumalink::json::spec::enum_value<BackgroundMode::Brightest, "brightest",
                                         lumalink::json::schema_meta::title<"Brightest">>,
        lumalink::json::spec::enum_value<BackgroundMode::Darkest, "darkest",
                                         lumalink::json::schema_meta::title<"Darkest">>,
        lumalink::json::spec::enum_value<BackgroundMode::Average, "average",
                                         lumalink::json::schema_meta::title<"Average">>,
        lumalink::json::spec::enum_value<BackgroundMode::BrightestComplimentary, "brightest_complimentary",
                                         lumalink::json::schema_meta::title<"Brightest Complimentary">>,
        lumalink::json::spec::enum_value<BackgroundMode::DarkestComplimentary, "darkest_complimentary",
                                         lumalink::json::schema_meta::title<"Darkest Complimentary">>,
        lumalink::json::spec::enum_value<BackgroundMode::AverageComplimentary, "average_complimentary",
                                         lumalink::json::schema_meta::title<"Average Complimentary">>>>;

} // namespace lumalink::effects