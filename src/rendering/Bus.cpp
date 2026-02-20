#include "rendering/Bus.h"

#include "rendering/BusDigital.h"

namespace PicoLED
{

// ─── Construction ──────────────────────────────────────────────

Bus::Bus(BusConfig config)
    : config_(std::move(config))
{
}

// ─── Lifecycle ─────────────────────────────────────────────────

void Bus::begin()
{
    pixels_.assign(config_.length, Color::black());
    valid_ = true;
}

void Bus::cleanup()
{
    pixels_.clear();
    valid_ = false;
}

// ─── Pixel access ──────────────────────────────────────────────

void Bus::setPixel(uint16_t index, Color color)
{
    if (index >= config_.length)
    {
        return;
    }

    // Apply per-bus brightness scaling.
    if (brightness_ < 255)
    {
        color = color.withBrightness(brightness_);
    }

    const uint16_t physIndex = config_.reversed
        ? static_cast<uint16_t>(config_.length - 1 - index)
        : index;

    pixels_[physIndex] = color;
}

Color Bus::getPixel(uint16_t index) const
{
    if (index >= config_.length)
    {
        return Color::black();
    }

    const uint16_t physIndex = config_.reversed
        ? static_cast<uint16_t>(config_.length - 1 - index)
        : index;

    return pixels_[physIndex];
}

// ─── Factory ───────────────────────────────────────────────────

std::unique_ptr<Bus> Bus::create(BusConfig config)
{
    switch (config.type)
    {
        case BusType::WS2812:
        case BusType::SK6812:
        case BusType::WS2811:
        case BusType::WS2813:
        case BusType::APA102:
            return std::make_unique<BusDigital>(std::move(config));

        case BusType::PWM_RGB:
        case BusType::OnOff:
        case BusType::DDP_RGB:
            // Not yet implemented — return nullptr.
            return nullptr;
    }

    return nullptr;
}

} // namespace PicoLED
