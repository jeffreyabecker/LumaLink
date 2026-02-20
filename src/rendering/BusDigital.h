#pragma once

#include "rendering/Bus.h"

namespace PicoLED
{

/// Digital addressable LED bus backed by NeoPixelBus.
/// Uses RP2040 PIO state machines for precise timing.
///
/// The pixel buffer lives in the base Bus class.  BusDigital
/// owns the NeoPixelBus driver and flushes the buffer to
/// hardware in show().
class BusDigital : public Bus
{
public:
    explicit BusDigital(BusConfig config);
    ~BusDigital() override;

    void begin() override;
    void show() override;
    void cleanup() override;

private:
    /// Type-erased NeoPixelBus instance allocated in begin().
    void* busPtr_ = nullptr;
};

} // namespace PicoLED
