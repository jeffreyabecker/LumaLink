#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "modules/fire/firmware/FireHotspotCodec.h"
#include "render/BaseEffect.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"

namespace lumalink::render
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
            const fire::HotspotDecodeResult hotspot = fire::resolveHotspot(pixels[index], settings_.hotspotSource);
            lw::Color pixel = pixels[index];
            fire::clearHotspotMetadata(pixel);

            if (settings_.hotspotSource == fire::HotspotSourceMode::EncodedOnly && !hotspot.foundEncoded)
            {
                pixels[index] = pixel;
                continue;
            }

            const uint16_t level =
                effects_helper::interpolateUnitU16(settings_.minimumLevel, settings_.maximumLevel, hotspot.level);
            pixels[index] = scaleColor(pixel, level);
        }
    }

  private:
    struct ParameterSettings
    {
        uint16_t minimumLevel = DefaultMinimumLevel;
        uint16_t maximumLevel = DefaultMaximumLevel;
        fire::HotspotSourceMode hotspotSource = fire::HotspotSourceMode::Auto;
    };

    class FireBrightnessOverlayParameterSettingsApplicator
        : public effects_helper::DynamicSettingsApplicator<ParameterSettings>
    {
      public:
        FireBrightnessOverlayParameterSettingsApplicator()
            : effects_helper::DynamicSettingsApplicator<ParameterSettings>(makeApplicators())
        {
        }

      private:
        [[nodiscard]] static effects_helper::ParameterApplicatorMap<ParameterSettings> makeApplicators()
        {
            auto applicators = effects_helper::ParameterApplicatorBuilder<ParameterSettings>()
                                   .addWaveformFractionValue(effects_helper::MinimumLevelParameterId,
                                                             [](ParameterSettings& settings, const uint16_t value)
                                                             { settings.minimumLevel = value; })
                                   .addWaveformFractionValue(effects_helper::MaximumLevelParameterId,
                                                             [](ParameterSettings& settings, const uint16_t value)
                                                             { settings.maximumLevel = value; })
                                   .build();
            applicators.emplace(fire::HotspotSourceParameterId, &applyHotspotSource);
            return applicators;
        }

        static void applyHotspotSource(const EffectParameterValue& value, EffectRenderingContext&,
                                       ParameterSettings& settings)
        {
            if (const std::string* concreteValue = std::get_if<std::string>(&value))
            {
                settings.hotspotSource = fire::parseHotspotSourceMode(*concreteValue);
            }
        }
    };

    [[nodiscard]] static lw::Color scaleColor(const lw::Color& color, const uint16_t level)
    {
        return lw::Color{
            effects_helper::scaleUnitU16(color['R'], level), effects_helper::scaleUnitU16(color['G'], level),
            effects_helper::scaleUnitU16(color['B'], level), 0U,
            effects_helper::scaleUnitU16(color['W'], level),
        };
    }

    FireBrightnessOverlayParameterSettingsApplicator parameterSettingsApplicator_{};
    ParameterSettings settings_{};
};

} // namespace lumalink::render
