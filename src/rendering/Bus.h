#pragma once

#include <Arduino.h>
#include <memory>
#include <stdint.h>

#include "rendering/BusBase.h"
#include "rendering/BusConfig.h"
#include "rendering/Color.h"

namespace PicoLED
{

/// Pixel-transform wrapper around a BusBase implementation.
/// Owns both the BusConfig and the BusBase instance.
/// RenderingController creates and owns Bus instances.
///
/// Bus intercepts pixel writes to apply per-bus transforms
/// (currently brightness scaling) before forwarding to the
/// underlying hardware bus.  Additional transforms (gamma,
/// white balance, power capping) can be added here without
/// touching BusBase subclasses.
class Bus
{
public:
    /// Constructs the appropriate BusBase implementation internally
    /// via type dispatch.  config_ is initialised before impl_ is
    /// created, so the reference passed to BusBase is always stable.
    explicit Bus(BusConfig config);

    // Non-copyable: BusBase holds a reference to config_.
    Bus(const Bus&) = delete;
    Bus& operator=(const Bus&) = delete;

    // Movable only via pointer (std::unique_ptr<Bus>).
    Bus(Bus&&) = delete;
    Bus& operator=(Bus&&) = delete;

    /// Initialise the underlying hardware bus.
    void begin();

    /// Flush pixel data to the physical bus.
    void show();

    /// Release hardware resources.
    void cleanup();

    /// Write a pixel color through the transformation pipeline.
    /// Applies brightness scaling before forwarding to impl_.
    void setPixelColor(uint16_t index, Color color);

    /// Read back a raw pixel color from the underlying bus.
    [[nodiscard]] Color getPixelColor(uint16_t index) const;

    /// Per-bus brightness scalar applied to all pixel writes (0–255).
    void setBrightness(uint8_t bri);
    [[nodiscard]] uint8_t brightness() const { return brightness_; }

    /// True after a successful begin().
    [[nodiscard]] bool isValid() const;

    /// True if the bus type carries RGB channels.
    [[nodiscard]] bool hasRgb() const { return busHasRgb(config_.type); }

    /// Number of white channels this bus carries (0, 1, or 2).
    [[nodiscard]] uint8_t whiteChannels() const { return busWhiteChannels(config_.type); }

    /// Unique string key identifying this bus.
    [[nodiscard]] const String& key() const { return config_.key; }

    /// The config used to create this bus.
    [[nodiscard]] const BusConfig& config() const { return config_; }

    /// Direct access to the underlying BusBase (diagnostics / testing only).
    [[nodiscard]] BusBase* impl() const { return impl_.get(); }

private:
    /// Factory: create the right BusBase subclass for config_.type.
    [[nodiscard]] static std::unique_ptr<BusBase> createImpl(const BusConfig& config);

    BusConfig config_;
    std::unique_ptr<BusBase> impl_;
    uint8_t brightness_ = 255;
};

} // namespace PicoLED
