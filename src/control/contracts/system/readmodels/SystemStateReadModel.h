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
    uint8_t brightness = 255;
};

} // namespace PicoLED