#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace PicoLED
{

struct ApplySystemStateCommand
{
    static constexpr std::string_view TypeKey = "command.system.state.apply";

    std::optional<bool> powerEnabled;
};

} // namespace PicoLED