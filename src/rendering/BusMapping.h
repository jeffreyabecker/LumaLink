#pragma once

#include <Arduino.h>
#include <stdint.h>

namespace PicoLED
{

class Bus;

/// Serialisable bus-mapping specification using a bus key string.
/// Stored in SegmentConfig and resolved to a live BusMapping at runtime.
struct BusMappingConfig
{
    String busKey;
    uint16_t busLocalStart      = 0;
    uint16_t segmentLocalStart  = 0;
    uint16_t length             = 0;
};

/// Runtime-resolved bus mapping with a live Bus pointer.
/// Built from BusMappingConfig by RenderingController.
struct BusMapping
{
    Bus* bus                    = nullptr;
    uint16_t busLocalStart      = 0;
    uint16_t segmentLocalStart  = 0;
    uint16_t length             = 0;
};

} // namespace PicoLED
