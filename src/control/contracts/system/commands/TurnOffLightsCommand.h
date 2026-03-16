#pragma once

#include <string_view>

namespace PicoLED
{

struct TurnOffLightsCommand
{
    static constexpr std::string_view TypeKey = "command.system.lights.off";
};

} // namespace PicoLED