#pragma once

#include <Arduino.h>
#include <functional>
#include <memory>
#include <stdint.h>
#include <vector>

#include "rendering/BusConfig.h"
#include "rendering/Color.h"

namespace PicoLED
{

    /// Color transform function applied to every pixel on write.
    using ColorTransform = std::function<Color(Color)>;

    /// Base class for all LED bus types.
    ///
    /// Bus owns a BusConfig, an in-memory pixel buffer, and an optional
    /// color transform.  Pixel reads/writes go through the buffer.  The
    /// virtual show() method flushes the buffer to the physical hardware.
    ///
    /// Subclasses (BusDigital, etc.) implement begin(), show(), and
    /// cleanup() for a specific protocol.
    ///
    /// RenderingController creates Bus instances via the static factory
    /// Bus::create() and owns them through std::unique_ptr<Bus>.
    class Bus
    {
    public:
        explicit Bus(BusConfig config, ColorTransform transform = nullptr);
        virtual ~Bus() = default;

        // Non-copyable, non-movable (owned via unique_ptr).
        Bus(const Bus &) = delete;
        Bus &operator=(const Bus &) = delete;
        Bus(Bus &&) = delete;
        Bus &operator=(Bus &&) = delete;

        // ─── Lifecycle ─────────────────────────────────────

        /// Initialise the hardware bus and allocate the pixel buffer.
        /// Subclasses must call Bus::begin() to size the buffer.
        virtual void begin();

        /// Flush the pixel buffer to the physical bus.
        virtual void show() = 0;

        /// Release hardware resources.
        virtual void cleanup();

        // ─── Pixel access (buffer) ─────────────────────────

        /// Write a pixel color into the buffer.
        /// Applies the color transform (if set) and reversed-index mapping.
        void setPixel(uint16_t index, Color color);

        /// Read a pixel color from the buffer.
        [[nodiscard]] Color getPixel(uint16_t index) const;

        // ─── Queries ───────────────────────────────────────

        /// True after a successful begin().
        [[nodiscard]] bool isValid() const { return valid_; }

        /// True if the bus type carries RGB channels.
        [[nodiscard]] bool hasRgb() const { return busHasRgb(config_.type); }

        /// Number of white channels this bus carries (0, 1, or 2).
        [[nodiscard]] uint8_t whiteChannels() const { return busWhiteChannels(config_.type); }

        /// Unique string key identifying this bus.
        [[nodiscard]] const String &key() const { return config_.key; }

        /// Number of pixels on this bus (unpacked from BusParam::Length at begin()).
        [[nodiscard]] uint16_t length() const { return length_; }

        /// True if pixel indices are stored in reversed physical order.
        [[nodiscard]] bool reversed() const { return reversed_; }

        /// True if the output signal is logically inverted.
        [[nodiscard]] bool invertedOutput() const { return invertedOutput_; }

        /// The config used to create this bus.
        [[nodiscard]] const BusConfig &config() const { return config_; }

        /// Direct access to the pixel buffer.
        [[nodiscard]] const std::vector<Color> &pixels() const { return pixels_; }

        // ─── Factory ───────────────────────────────────────

        /// Create the appropriate Bus subclass for the given config.
        [[nodiscard]] static std::unique_ptr<Bus> create(
            BusConfig config, ColorTransform transform = nullptr);

    protected:
        BusConfig config_;
        std::vector<Color> pixels_;
        bool valid_ = false;
        uint16_t length_ = 0;         ///< Cached from BusParam::Length.
        bool reversed_ = false;       ///< Cached from BusParam::Reversed.
        bool invertedOutput_ = false; ///< Cached from BusParam::InvertedOutput.

    private:
        ColorTransform transform_;
    };

} // namespace PicoLED
