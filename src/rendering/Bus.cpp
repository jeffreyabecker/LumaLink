#include "rendering/Bus.h"

#include "rendering/BusDigital.h"

namespace PicoLED
{

// ─── Construction ──────────────────────────────────────────────

Bus::Bus(BusConfig config)
    : config_(config)
    , impl_(createImpl(config_))
{
}

// ─── Lifecycle ─────────────────────────────────────────────────

void Bus::begin()
{
    if (impl_)
    {
        impl_->begin();
    }
}

void Bus::show()
{
    if (impl_)
    {
        impl_->show();
    }
}

void Bus::cleanup()
{
    if (impl_)
    {
        impl_->cleanup();
    }
}

// ─── Pixel access ──────────────────────────────────────────────

void Bus::setPixelColor(uint16_t index, Color color)
{
    if (!impl_)
    {
        return;
    }

    // Apply per-bus brightness scaling.
    if (brightness_ < 255)
    {
        color = color.withBrightness(brightness_);
    }

    impl_->setPixelColor(index, color);
}

Color Bus::getPixelColor(uint16_t index) const
{
    if (!impl_)
    {
        return Color::black();
    }

    return impl_->getPixelColor(index);
}

// ─── Brightness ────────────────────────────────────────────────

void Bus::setBrightness(uint8_t bri)
{
    brightness_ = bri;
}

// ─── Queries ───────────────────────────────────────────────────

bool Bus::isValid() const
{
    return impl_ && impl_->isValid();
}

// ─── Factory ───────────────────────────────────────────────────

std::unique_ptr<BusBase> Bus::createImpl(const BusConfig& config)
{
    switch (config.type)
    {
        case BusType::WS2812:
        case BusType::SK6812:
        case BusType::WS2811:
        case BusType::WS2813:
        case BusType::APA102:
            return std::make_unique<BusDigital>(config);

        case BusType::PWM_RGB:
        case BusType::OnOff:
        case BusType::DDP_RGB:
            // Not yet implemented — return nullptr so Bus reports !isValid().
            return nullptr;
    }

    return nullptr;
}

} // namespace PicoLED
