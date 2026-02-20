#pragma once

#include "rendering/BusBase.h"

namespace PicoLED
{

/// Digital addressable LED bus backed by NeoPixelBus.
/// Uses RP2040 PIO state machines for precise timing.
class BusDigital : public BusBase
{
public:
    /// @param config  Reference to the BusConfig owned by the wrapping Bus.
    explicit BusDigital(const BusConfig& config);
    ~BusDigital() override;

    void begin() override;
    void show() override;
    void setPixelColor(uint16_t index, Color color) override;
    [[nodiscard]] Color getPixelColor(uint16_t index) const override;
    void cleanup() override;

private:
    /// Type-erased NeoPixelBus instance allocated in begin().
    /// The concrete template type depends on config_.type and config_.colorOrder.
    /// Deleted via typed dispatch in cleanup() / destructor.
    void* busPtr_ = nullptr;
};

} // namespace PicoLED
