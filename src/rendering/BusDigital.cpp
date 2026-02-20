#include "rendering/BusDigital.h"

#include <Arduino.h>
#include <NeoPixelBusLg.h>

namespace PicoLED
{

    // ─── Type aliases for the PIO-based NeoPixelBus variants ───────
    using NeoPixelBusRgb = NeoPixelBusLg<NeoGrbFeature, NeoWs2812xMethod, NeoGammaTableMethod>;
    using NeoPixelBusRgbw = NeoPixelBusLg<NeoGrbwFeature, NeoWs2812xMethod, NeoGammaTableMethod>;

    // ─── Construction / destruction ────────────────────────────────

    BusDigital::BusDigital(BusConfig config, ColorTransform transform)
        : Bus(std::move(config), std::move(transform))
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

        // Unpack digital-specific parameters.
        pin_          = config_.getParameterValue<ParamPinNumber>(BusParam::Pin,          static_cast<ParamPinNumber>(16));
        pioUnit_      = config_.getParameterValue<ParamUInt8>(BusParam::PioUnit,          static_cast<ParamUInt8>(0));
        frequencyKHz_ = config_.getParameterValue<ParamUInt16>(BusParam::FrequencyKHz,    static_cast<ParamUInt16>(800));
        invertGamma_  = config_.getParameterValue<ParamBool>(BusParam::InvertGamma,       false);
        gammaMethod_  = config_.getParameterValue<ParamString>(BusParam::GammaMethod,     ParamString("table"));

        // Peek at length before initialising base — Bus::begin() marks valid_=true.
        const auto len = static_cast<uint16_t>(
            config_.getParameterValue<ParamUInt16>(BusParam::Length, 1u));
        if (len == 0)
        {
            return;
        }

        // Allocate pixel buffer in the base class (also caches length_ / reversed_).
        Bus::begin();

        if (busWhiteChannels(config_.type) > 0)
        {
            auto *bus = new NeoPixelBusRgbw(length_, pin_);
            bus->Begin();
            bus->ClearTo(RgbwColor(0));
            bus->Show();
            busPtr_ = bus;
        }
        else
        {
            auto *bus = new NeoPixelBusRgb(length_, pin_);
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

        for (uint16_t i = 0; i < length_; ++i)
        {
            const Color &c = pixels_[i];
            if (rgbw)
            {
                static_cast<NeoPixelBusRgbw *>(busPtr_)->SetPixelColor(
                    i, RgbwColor(c.r, c.g, c.b, c.coolWhite));
            }
            else
            {
                static_cast<NeoPixelBusRgb *>(busPtr_)->SetPixelColor(
                    i, RgbColor(c.r, c.g, c.b));
            }
        }

        if (rgbw)
        {
            static_cast<NeoPixelBusRgbw *>(busPtr_)->Show();
        }
        else
        {
            static_cast<NeoPixelBusRgb *>(busPtr_)->Show();
        }
    }

    void BusDigital::cleanup()
    {
        if (busPtr_ != nullptr)
        {
            if (busWhiteChannels(config_.type) > 0)
            {
                delete static_cast<NeoPixelBusRgbw *>(busPtr_);
            }
            else
            {
                delete static_cast<NeoPixelBusRgb *>(busPtr_);
            }

            busPtr_ = nullptr;
        }

        Bus::cleanup();
    }

} // namespace PicoLED
