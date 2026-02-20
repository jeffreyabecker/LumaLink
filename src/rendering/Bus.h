#pragma once

#include <Arduino.h>
#include <memory>
#include <stdint.h>
#include <vector>

#include "rendering/BusConfig.h"
#include "rendering/Color.h"

namespace PicoLED
{

/// Base class for all LED bus types.
///
/// Bus owns a BusConfig, an in-memory pixel buffer, and brightness
/// state.  Pixel reads/writes go through the buffer.  The virtual
/// show() method flushes the buffer to the physical hardware.
///
/// Subclasses (BusDigital, etc.) implement begin(), show(), and
/// cleanup() for a specific protocol.
///
/// RenderingController creates Bus instances via the static factory
/// Bus::create() and owns them through std::unique_ptr<Bus>.
class Bus
{
public:
    explicit Bus(BusConfig config);
    virtual ~Bus() = default;

    // Non-copyable, non-movable (owned via unique_ptr).
    Bus(const Bus&) = delete;
    Bus& operator=(const Bus&) = delete;
    Bus(Bus&&) = delete;
    Bus& operator=(Bus&&) = delete;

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
    /// Applies per-bus brightness scaling and reversed-index mapping.
    void setPixel(uint16_t index, Color color);

    /// Read a pixel color from the buffer.
    [[nodiscard]] Color getPixel(uint16_t index) const;

    // ─── Brightness ────────────────────────────────────

    /// Per-bus brightness scalar applied to all pixel writes (0–255).
    void setBrightness(uint8_t bri) { brightness_ = bri; }
    [[nodiscard]] uint8_t brightness() const { return brightness_; }

    // ─── Queries ───────────────────────────────────────

    /// True after a successful begin().
    [[nodiscard]] bool isValid() const { return valid_; }

    /// True if the bus type carries RGB channels.
    [[nodiscard]] bool hasRgb() const { return busHasRgb(config_.type); }

    /// Number of white channels this bus carries (0, 1, or 2).
    [[nodiscard]] uint8_t whiteChannels() const { return busWhiteChannels(config_.type); }

    /// Unique string key identifying this bus.
    [[nodiscard]] const String& key() const { return config_.key; }

    /// The config used to create this bus.
    [[nodiscard]] const BusConfig& config() const { return config_; }

    /// Direct access to the pixel buffer.
    [[nodiscard]] const std::vector<Color>& pixels() const { return pixels_; }

    // ─── Factory ───────────────────────────────────────

    /// Create the appropriate Bus subclass for the given config.
    [[nodiscard]] static std::unique_ptr<Bus> create(BusConfig config);

protected:
    BusConfig config_;
    std::vector<Color> pixels_;
    bool valid_ = false;

private:
    uint8_t brightness_ = 255;
};

} // namespace PicoLED
