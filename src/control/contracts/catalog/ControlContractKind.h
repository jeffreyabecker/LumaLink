#pragma once

#include <cstdint>
#include <string_view>

namespace PicoLED
{

enum class ControlContractKind : uint8_t
{
    Command,
    Query,
    Event,
};

[[nodiscard]] inline const char* controlContractKindName(const ControlContractKind kind)
{
    switch (kind)
    {
        case ControlContractKind::Command:
            return "command";
        case ControlContractKind::Query:
            return "query";
        case ControlContractKind::Event:
            return "event";
    }

    return "command";
}

[[nodiscard]] inline ControlContractKind controlContractKindFromString(const std::string_view kind)
{
    if (kind == "query")
    {
        return ControlContractKind::Query;
    }

    if (kind == "event")
    {
        return ControlContractKind::Event;
    }

    return ControlContractKind::Command;
}

} // namespace PicoLED