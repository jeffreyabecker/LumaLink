#pragma once

#include <LumaLinkJson.h>

#include <array>
#include <cstddef>
#include <cstdint>

#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/TypedEffect.h"
#include "modules/fire/firmware/FireHotspotCodec.h"

namespace lumalink::render
{

struct FireBrightnessOverlaySettingsPublic
{
    float minimumLevel = 0.0f;
    float maximumLevel = 1.0f;
    fire::HotspotSourceMode hotspotSource = fire::HotspotSourceMode::Auto;
};

struct FireBrightnessOverlaySettingsNormalized
{
    uint16_t minimumLevel = 0U;
    uint16_t maximumLevel = 65535U;
    fire::HotspotSourceMode hotspotSource = fire::HotspotSourceMode::Auto;
};

using FireHotspotSourceSpec = lumalink::json::spec::enum_string<
    fire::HotspotSourceMode, lumalink::json::spec::enum_values<
                                 lumalink::json::spec::enum_value<fire::HotspotSourceMode::Auto, "auto",
                                                                  lumalink::json::schema_meta::title<"Auto">>,
                                 lumalink::json::spec::enum_value<fire::HotspotSourceMode::EncodedOnly, "encoded_only",
                                                                  lumalink::json::schema_meta::title<"Encoded Only">>,
                                 lumalink::json::spec::enum_value<fire::HotspotSourceMode::DerivedOnly, "derived_only",
                                                                  lumalink::json::schema_meta::title<"Derived Only">>>>;

using FireBrightnessOverlaySettingsPublicSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"minimumLevel", lumalink::json::spec::number<>>,
                                 lumalink::json::spec::field<"maximumLevel", lumalink::json::spec::number<>>,
                                 lumalink::json::spec::field<"hotspotSource", FireHotspotSourceSpec>>;

using FireBrightnessOverlaySettingsNormalizationSpec =
    lumalink::effects::normalization::spec<lumalink::effects::normalization::unit_interval<float>,
                                           lumalink::effects::normalization::unit_interval<float>,
                                           lumalink::effects::normalization::passthrough<fire::HotspotSourceMode>>;

using FireBrightnessOverlayBase =
    effects::TypedEffect<FireBrightnessOverlaySettingsPublic, FireBrightnessOverlaySettingsPublicSpec,
                         FireBrightnessOverlaySettingsNormalized, FireBrightnessOverlaySettingsNormalizationSpec>;

class FireBrightnessOverlay : public FireBrightnessOverlayBase
{
  public:
    using FireBrightnessOverlayBase::setParameters;

    static constexpr uint32_t SyncTypeCode = 0x4642524Fu;
    static constexpr uint16_t DefaultMinimumLevel = 0U;
    static constexpr uint16_t DefaultMaximumLevel = 65535U;

    FireBrightnessOverlay() = default;

    uint32_t typeCode() const override { return SyncTypeCode; }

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
                effects::interpolateUnitU16(settings_.minimumLevel, settings_.maximumLevel, hotspot.level);
            pixels[index] = scaleColor(pixel, level);
        }
    }

  private:
    static lw::Color scaleColor(const lw::Color& color, uint16_t level)
    {
        return lw::Color{
            effects::scaleUnitU16(color['R'], level), effects::scaleUnitU16(color['G'], level),
            effects::scaleUnitU16(color['B'], level), 0U,
            effects::scaleUnitU16(color['W'], level),
        };
    }
};

} // namespace lumalink::render
