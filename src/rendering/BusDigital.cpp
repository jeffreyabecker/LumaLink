#include "rendering/BusDigital.h"

#include <Arduino.h>
#include <NeoPixelBus.h>

namespace PicoLED
{

// ─── Type aliases for the PIO-based NeoPixelBus variants ───────
using NeoPixelBusRgb  = NeoPixelBus<NeoGrbFeature,  NeoWs2812xMethod>;
using NeoPixelBusRgbw = NeoPixelBus<NeoGrbwFeature, NeoWs2812xMethod>;

// ─── Construction / destruction ────────────────────────────────

BusDigital::BusDigital(BusConfig config)
    : Bus(std::move(config))
{
}

BusDigital::~BusDigital()
{
    cleanup();
}

// ─── Lifecycle ─────────────────────────────────────────────────

void BusDigital::begin()
{
    cleanup();

    if (config_.length == 0)
    {
        return;
    }

    // Allocate the pixel buffer in the base class.
    Bus::begin();

    if (busWhiteChannels(config_.type) > 0)
    {
        auto* bus = new NeoPixelBusRgbw(config_.length, config_.pins[0]);
        bus->Begin();
        bus->ClearTo(RgbwColor(0));
        bus->Show();
        busPtr_ = bus;
    }
    else
    {
        auto* bus = new NeoPixelBusRgb(config_.length, config_.pins[0]);
        bus->Begin();
        bus->ClearTo(RgbColor(0));
        bus->Show();
        busPtr_ = bus;
    }
}

void BusDigital::show()
{
    if (!valid_ || busPtr_ == nullptr)
    {
        return;
    }

    const bool rgbw = busWhiteChannels(config_.type) > 0;

    for (uint16_t i = 0; i < config_.length; ++i)
    {
        const Color& c = pixels_[i];
        if (rgbw)
        {
            static_cast<NeoPixelBusRgbw*>(busPtr_)->SetPixelColor(
                i, RgbwColor(c.r, c.g, c.b, c.coolWhite));
        }
        else
        {
            static_cast<NeoPixelBusRgb*>(busPtr_)->SetPixelColor(
                i, RgbColor(c.r, c.g, c.b));
        }
    }

    if (rgbw)
    {
        static_cast<NeoPixelBusRgbw*>(busPtr_)->Show();
    }
    else
    {
        static_cast<NeoPixelBusRgb*>(busPtr_)->Show();
    }
}

void BusDigital::cleanup()
{
    if (busPtr_ != nullptr)
    {
        if (busWhiteChannels(config_.type) > 0)
        {
            delete static_cast<NeoPixelBusRgbw*>(busPtr_);
        }
        else
        {
            delete static_cast<NeoPixelBusRgb*>(busPtr_);
        }

        busPtr_ = nullptr;
    }

    Bus::cleanup();
}

} // namespace PicoLED
