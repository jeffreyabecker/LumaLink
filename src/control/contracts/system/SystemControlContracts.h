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
    std::optional<uint16_t> brightness;
};

struct GetSystemStateQuery
{
    static constexpr std::string_view TypeKey = "query.system.state";
};

struct SystemStateReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t generatedAtMs = 0;
    bool powerEnabled = true;
    uint8_t brightness = 255;
    uint32_t renderAppliedStateVersion = 0;
};

} // namespace PicoLED

#include "control/contracts/system/SystemControlJsonCodecs.h"