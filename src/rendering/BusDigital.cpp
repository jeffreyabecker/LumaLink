#include "rendering/BusDigital.h"

#include <Arduino.h>
#include <NeoPixelBus.h>

namespace PicoLED
{

// ─── Type aliases for the PIO-based NeoPixelBus variants ───────
// On RP2040/RP2350, the default NeoWs2812xMethod maps to Rp2040x4Pio1.
// We use it directly so NeoPixelBus picks the platform default.
using NeoPixelBusRgb  = NeoPixelBus<NeoGrbFeature,  NeoWs2812xMethod>;
using NeoPixelBusRgbw = NeoPixelBus<NeoGrbwFeature, NeoWs2812xMethod>;

// ─── Construction / destruction ────────────────────────────────

BusDigital::BusDigital(const BusConfig& config)
    : BusBase(config)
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

    if (busWhiteChannels(config_.type) > 0)
    {
        auto* bus = new NeoPixelBusRgbw(config_.length, config_.pin);
        bus->Begin();
        bus->ClearTo(RgbwColor(0));
        bus->Show();
        busPtr_ = bus;
    }
    else
    {
        auto* bus = new NeoPixelBusRgb(config_.length, config_.pin);
        bus->Begin();
        bus->ClearTo(RgbColor(0));
        bus->Show();
        busPtr_ = bus;
    }

    valid_ = true;
}

void BusDigital::show()
{
    if (!valid_ || busPtr_ == nullptr)
    {
        return;
    }

    if (busWhiteChannels(config_.type) > 0)
    {
        static_cast<NeoPixelBusRgbw*>(busPtr_)->Show();
    }
    else
    {
        static_cast<NeoPixelBusRgb*>(busPtr_)->Show();
    }
}

void BusDigital::setPixelColor(uint16_t index, Color color)
{
    if (!valid_ || busPtr_ == nullptr || index >= config_.length)
    {
        return;
    }

    const uint16_t physIndex = config_.reversed
        ? (config_.length - 1 - index)
        : index;

    if (busWhiteChannels(config_.type) > 0)
    {
        static_cast<NeoPixelBusRgbw*>(busPtr_)->SetPixelColor(
            physIndex, RgbwColor(color.r, color.g, color.b, color.coolWhite));
    }
    else
    {
        static_cast<NeoPixelBusRgb*>(busPtr_)->SetPixelColor(
            physIndex, RgbColor(color.r, color.g, color.b));
    }
}

Color BusDigital::getPixelColor(uint16_t index) const
{
    if (!valid_ || busPtr_ == nullptr || index >= config_.length)
    {
        return Color::black();
    }

    const uint16_t physIndex = config_.reversed
        ? (config_.length - 1 - index)
        : index;

    if (busWhiteChannels(config_.type) > 0)
    {
        RgbwColor c = static_cast<NeoPixelBusRgbw*>(busPtr_)->GetPixelColor(physIndex);
        return Color(c.R, c.G, c.B, c.W, 0);
    }
    else
    {
        RgbColor c = static_cast<NeoPixelBusRgb*>(busPtr_)->GetPixelColor(physIndex);
        return Color(c.R, c.G, c.B);
    }
}

void BusDigital::cleanup()
{
    if (busPtr_ == nullptr)
    {
        return;
    }

    if (busWhiteChannels(config_.type) > 0)
    {
        delete static_cast<NeoPixelBusRgbw*>(busPtr_);
    }
    else
    {
        delete static_cast<NeoPixelBusRgb*>(busPtr_);
    }

    busPtr_ = nullptr;
    valid_ = false;
}

} // namespace PicoLED
