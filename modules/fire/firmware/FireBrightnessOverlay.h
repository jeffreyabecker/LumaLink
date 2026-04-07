#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "modules/fire/firmware/FireHotspotCodec.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace LumaLink::Render
{

class FireBrightnessOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x4642524Fu;
    static constexpr uint16_t DefaultMinimumLevel = 0U;
    static constexpr uint16_t DefaultMaximumLevel = 65535U;

    FireBrightnessOverlay() = default;

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const EffectParameterSet& parameters, EffectRenderingContext& context) override
    {
        settings_ = parameterSettingsApplicator_.apply(parameters, context, settings_);
    }

  protected:
    void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface&,
                      const EffectRenderingContext&) override
    {
        for (std::size_t index = 0; index < pixels.size(); ++index)
        {
            const Fire::HotspotDecodeResult hotspot = Fire::resolveHotspot(pixels[index], settings_.hotspotSource);
            lw::Color pixel = pixels[index];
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
    }

  private:
    struct ParameterSettings
    {
        uint16_t minimumLevel = DefaultMinimumLevel;
        uint16_t maximumLevel = DefaultMaximumLevel;
        Fire::HotspotSourceMode hotspotSource = Fire::HotspotSourceMode::Auto;
    };

    class FireBrightnessOverlayParameterSettingsApplicator
        : public EffectsHelper::DynamicSettingsApplicator<ParameterSettings>
    {
      public:
        FireBrightnessOverlayParameterSettingsApplicator()
            : EffectsHelper::DynamicSettingsApplicator<ParameterSettings>(makeApplicators())
        {
        }

      private:
        [[nodiscard]] static EffectsHelper::ParameterApplicatorMap<ParameterSettings> makeApplicators()
        {
            auto applicators = EffectsHelper::ParameterApplicatorBuilder<ParameterSettings>()
                                   .addWaveformFractionValue(EffectsHelper::MinimumLevelParameterId,
                                                             [](ParameterSettings& settings, const uint16_t value)
                                                             { settings.minimumLevel = value; })
                                   .addWaveformFractionValue(EffectsHelper::MaximumLevelParameterId,
                                                             [](ParameterSettings& settings, const uint16_t value)
                                                             { settings.maximumLevel = value; })
                                   .build();
            applicators.emplace(Fire::HotspotSourceParameterId, &applyHotspotSource);
            return applicators;
        }

        static void applyHotspotSource(const EffectParameterValue& value, EffectRenderingContext&,
                                       ParameterSettings& settings)
        {
            if (const std::string* concreteValue = std::get_if<std::string>(&value))
            {
                settings.hotspotSource = Fire::parseHotspotSourceMode(*concreteValue);
            }
        }
    };

    [[nodiscard]] static lw::Color scaleColor(const lw::Color& color, const uint16_t level)
    {
        return lw::Color{
            EffectsHelper::scaleUnitU16(color['R'], level), EffectsHelper::scaleUnitU16(color['G'], level),
            EffectsHelper::scaleUnitU16(color['B'], level), 0U,
            EffectsHelper::scaleUnitU16(color['W'], level),
        };
    }

    FireBrightnessOverlayParameterSettingsApplicator parameterSettingsApplicator_{};
    ParameterSettings settings_{};
};

} // namespace LumaLink::Render
