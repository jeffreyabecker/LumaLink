#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "modules/fire/FireHotspotCodec.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace PicoLED::Render
{

class FireBrightnessOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x4642524Fu;
    static constexpr uint16_t DefaultMinimumLevel = 8192U;
    static constexpr uint16_t DefaultMaximumLevel = 65535U;

    explicit FireBrightnessOverlay(const uint32_t defaultScheduleHintTicks = BaseEffect::DefaultScheduleHintTicks)
        : BaseEffect(defaultScheduleHintTicks)
    {
    }

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        settings_ = EffectsHelper::applySettingsFromParameters(parameters, settings_);

        for (const auto& [parameterId, value] : parameters)
        {
            if (parameterId == Fire::HotspotSourceParameterId)
            {
                if (const std::string* concreteValue = std::get_if<std::string>(&value))
                {
                    settings_.hotspotSource = Fire::parseHotspotSourceMode(*concreteValue);
                }
            }
        }
    }

  protected:
    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface&, const EffectTimingContext&) override
    {
        for (std::size_t index = 0; index < pixels.size(); ++index)
        {
            const Fire::HotspotDecodeResult hotspot = Fire::resolveHotspot(pixels[index], settings_.hotspotSource);
            Color pixel = pixels[index];
            Fire::clearHotspotMetadata(pixel);

            if (settings_.hotspotSource == Fire::HotspotSourceMode::EncodedOnly && !hotspot.foundEncoded)
            {
                pixels[index] = pixel;
                continue;
            }

            const uint16_t level =
                EffectsHelper::interpolateUnitU16(settings_.minimumLevel, settings_.maximumLevel, hotspot.level);
            pixels[index] = scaleColor(pixel, level);
        }

        return defaultScheduleHintTicks();
    }

  private:
    struct ParameterSettings
    {
        uint16_t minimumLevel = DefaultMinimumLevel;
        uint16_t maximumLevel = DefaultMaximumLevel;
        Fire::HotspotSourceMode hotspotSource = Fire::HotspotSourceMode::Auto;
    };

    [[nodiscard]] static Color scaleColor(const Color& color, const uint16_t level)
    {
        return Color{
            EffectsHelper::scaleUnitU16(color['R'], level), EffectsHelper::scaleUnitU16(color['G'], level),
            EffectsHelper::scaleUnitU16(color['B'], level), 0U,
            EffectsHelper::scaleUnitU16(color['W'], level),
        };
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render
