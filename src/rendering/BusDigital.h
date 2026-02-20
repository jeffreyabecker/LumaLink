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
    explicit BusDigital(BusConfig config, ColorTransform transform = nullptr);
    ~BusDigital() override;

    void begin() override;
    void show() override;
    void cleanup() override;

    // ─── Accessors ─────────────────────────────────────

    /// Data pin index (GPIO number) for the bus output.
    [[nodiscard]] uint8_t pin() const { return pin_; }

    /// PIO unit index (0 or 1) used for this bus.
    [[nodiscard]] uint8_t pioUnit() const { return pioUnit_; }

    /// Clock frequency in kHz (APA102 / SPI-based buses).
    [[nodiscard]] uint16_t frequencyKHz() const { return frequencyKHz_; }

    /// True if the gamma curve is inverted before output.
    [[nodiscard]] bool invertGamma() const { return invertGamma_; }

    /// Gamma method name: "none", "table", "equation", or "cieLab".
    [[nodiscard]] const String& gammaMethod() const { return gammaMethod_; }

private:
    /// Type-erased NeoPixelBus instance allocated in begin().
    void*    busPtr_       = nullptr;
    uint8_t  pin_          = 16;    ///< Unpacked from BusParam::Pin.
    uint8_t  pioUnit_      = 0;     ///< Unpacked from BusParam::PioUnit.
    uint16_t frequencyKHz_ = 800;   ///< Unpacked from BusParam::FrequencyKHz.
    bool     invertGamma_  = false; ///< Unpacked from BusParam::InvertGamma.
    String   gammaMethod_  = "table"; ///< Unpacked from BusParam::GammaMethod.
};

} // namespace PicoLED
