#pragma once

#include <array>
#include <cstdint>
#include <LumaLinkJson.h>

namespace lumalink::render::effects_helper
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

struct BackgroundModeCodec: lumalink::json::enum_codec<BackgroundModeCodec, BackgroundMode>
{
       static constexpr std::array<json::traits::enum_mapping_entry<BackgroundMode>, 10> values{{
        {"black",    BackgroundMode::Black},
        {"white",   BackgroundMode::White},
        {"fill", BackgroundMode::Fill},
        {"fill_complimentary", BackgroundMode::FillComplimentary},
        {"brightest", BackgroundMode::Brightest},
        {"darkest", BackgroundMode::Darkest},
        {"average", BackgroundMode::Average},
        {"brightest_complimentary", BackgroundMode::BrightestComplimentary},
        {"darkest_complimentary", BackgroundMode::DarkestComplimentary},
        {"average_complimentary", BackgroundMode::AverageComplimentary},
    }};
};
using BackgroundModeSpec = json::spec::enum_string<BackgroundModeCodec>;

} // namespace lumalink::render::effects_helper