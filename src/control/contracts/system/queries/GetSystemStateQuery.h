#pragma once

#include <string_view>

namespace PicoLED
{

struct GetSystemStateQuery
{
    static constexpr std::string_view TypeKey = "query.system.state";
};

} // namespace PicoLED