#pragma once

#include <string_view>

namespace PicoLED
{

struct RebootCommand
{
    static constexpr std::string_view TypeKey = "command.system.reboot";
};

} // namespace PicoLED