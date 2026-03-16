#pragma once

#include <string_view>

namespace PicoLED
{

struct GetControlCatalogQuery
{
    static constexpr std::string_view TypeKey = "query.control.catalog";
};

} // namespace PicoLED