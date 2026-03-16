#pragma once

#include <cstdint>

namespace PicoLED
{

struct SystemStateReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t generatedAtMs = 0;
    bool powerEnabled = true;
};

} // namespace PicoLED