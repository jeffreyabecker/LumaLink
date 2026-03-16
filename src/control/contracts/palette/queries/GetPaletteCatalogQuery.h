#pragma once

#include <string_view>

namespace PicoLED
{

namespace PaletteControl
{

struct GetPaletteCatalogQuery
{
    static constexpr std::string_view TypeKey = "query.palette.catalog";
};

} // namespace PaletteControl

} // namespace PicoLED