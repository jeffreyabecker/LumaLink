#pragma once

#include <string>
#include <string_view>

namespace PicoLED
{

namespace PaletteControl
{

struct GetPaletteQuery
{
    static constexpr std::string_view TypeKey = "query.palette.get";

    std::string paletteId;
};

} // namespace PaletteControl

} // namespace PicoLED