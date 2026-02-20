#pragma once

#include <stdint.h>

#include "rendering/BusConfig.h"
#include "rendering/Color.h"

namespace PicoLED
{

    /// Pure-virtual base for hardware bus implementations.
    /// Concrete subclasses (BusDigital, etc.) handle the physical protocol.
    /// BusBase carries no brightness state — that concern lives in the Bus wrapper.
    class BusBase
    {
    public:
        /// @param config  Reference to the BusConfig owned by the wrapping Bus.
        ///                The reference must remain valid for the lifetime of this object.
        explicit BusBase(const BusConfig &config)
            : config_(config)
        {
        }

        virtual ~BusBase() = default;

        // Non-copyable, non-movable (holds a reference to external config).
        BusBase(const BusBase &) = delete;
        BusBase &operator=(const BusBase &) = delete;
        BusBase(BusBase &&) = delete;
        BusBase &operator=(BusBase &&) = delete;

        /// Initialise the hardware bus (allocate PIO resources, etc.).
        virtual void begin() = 0;

        /// Flush pixel data to the physical bus.
        virtual void show() = 0;

        /// Set a single pixel's color (index is local to this bus, 0-based).
        virtual void setPixelColor(uint16_t index, Color color) = 0;

        /// Read back a single pixel's color (index is local to this bus, 0-based).
        [[nodiscard]] virtual Color getPixelColor(uint16_t index) const = 0;

        /// Release hardware resources.
        virtual void cleanup() = 0;

        /// True after a successful begin().
        [[nodiscard]] bool isValid() const { return valid_; }

    protected:
        const BusConfig &config_;
        bool valid_ = false;
    };

} // namespace PicoLED
