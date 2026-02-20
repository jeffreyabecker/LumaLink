#include "rendering/Bus.h"

#include "rendering/BusDigital.h"

namespace PicoLED
{

    // ─── Construction ──────────────────────────────────────────────

    Bus::Bus(BusConfig config, ColorTransform transform)
        : config_(std::move(config)), transform_(std::move(transform))
    {
    }

    // ─── Lifecycle ─────────────────────────────────────────────────

    void Bus::begin()
    {
        length_ = config_.getParameterValue<ParamUInt16>(BusParam::Length, static_cast<ParamUInt16>(1));
        reversed_ = config_.getParameterValue<ParamBool>(BusParam::Reversed, false);
        invertedOutput_ = config_.getParameterValue<ParamBool>(BusParam::InvertedOutput, false);

        pixels_.assign(length_, Color::black());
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
        if (index >= length_)
        {
            return;
        }

        if (transform_)
        {
            color = transform_(color);
        }

        const uint16_t physIndex = reversed_
                                       ? static_cast<uint16_t>(length_ - 1 - index)
                                       : index;

        pixels_[physIndex] = color;
    }

    Color Bus::getPixel(uint16_t index) const
    {
        if (index >= length_)
        {
            return Color::black();
        }

        const uint16_t physIndex = reversed_
                                       ? static_cast<uint16_t>(length_ - 1 - index)
                                       : index;

        return pixels_[physIndex];
    }

    // ─── Factory ───────────────────────────────────────────────────

    std::unique_ptr<Bus> Bus::create(BusConfig config, ColorTransform transform)
    {
        switch (config.type)
        {
        case BusType::WS2812:
        case BusType::SK6812:
        case BusType::WS2811:
        case BusType::WS2813:
        case BusType::APA102:
            return std::make_unique<BusDigital>(std::move(config), std::move(transform));

        case BusType::PWM_RGB:
        case BusType::OnOff:
        case BusType::DDP_RGB:
            // Not yet implemented — return nullptr.
            return nullptr;
        }

        return nullptr;
    }

} // namespace PicoLED
