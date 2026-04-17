#pragma once

#include <LumaLinkJson.h>

#include <cstdint>
#include <tuple>

#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/TypedEffect.h"

namespace lumalink::effects
{

struct ComplementOverlaySettingsPublic
{
    float blendAmount = 1.0f;
    bool rgbOnly = true;
    uint32_t paletteStep = DefaultPaletteStep;
};

struct ComplementOverlaySettings
{
    uint16_t blendAmount = sanitizeUnitIntervalU16(1.0f);
    bool rgbOnly = true;
    uint32_t paletteStep = DefaultPaletteStep;
};

using ComplementOverlaySettingsPublicSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"blendAmount", lumalink::json::spec::number<>>,
                                 lumalink::json::spec::field<"rgbOnly", lumalink::json::spec::boolean<>>,
                                 lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using ComplementOverlaySettingsNormalizationSpec = lumalink::effects::normalization::spec<
    lumalink::effects::normalization::unit_interval<float>, lumalink::effects::normalization::passthrough<bool>,
    lumalink::effects::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

using ComplementOverlayBase = TypedEffect<ComplementOverlaySettingsPublic, ComplementOverlaySettingsPublicSpec,
                                          ComplementOverlaySettings, ComplementOverlaySettingsNormalizationSpec>;

class ComplementOverlay : public ComplementOverlayBase
{
  public:
    using ComplementOverlayBase::setParameters;

    static constexpr uint32_t SyncTypeCode = 0x434D504Fu;
    static constexpr float DefaultBlendAmount = 1.0f;
    static constexpr bool DefaultRgbOnly = true;

    ComplementOverlay() = default;

    uint32_t typeCode() const override { return SyncTypeCode; }

  protected:
    void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                      const render::EffectRenderingContext& timingContext) override
    {
        (void)timingContext;
        palette.update(settings_.paletteStep);

        if (pixels.size() == 0U || settings_.blendAmount == 0U)
        {
            return;
        }

        for (size_t index = 0; index < pixels.size(); ++index)
        {
            pixels[index] = blendTowardComplement(pixels[index], settings_.blendAmount, settings_.rgbOnly);
        }
    }

  private:
    static lw::Color complementColor(const lw::Color& color, bool rgbOnly)
    {
        lw::Color result{};
        result['R'] = static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['R']);
        result['G'] = static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['G']);
        result['B'] = static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['B']);
        result['C'] =
            rgbOnly ? color['C'] : static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['C']);
        result['W'] =
            rgbOnly ? color['W'] : static_cast<lw::Color::ComponentType>(lw::Color::MaxComponent - color['W']);
        return result;
    }

    static lw::Color blendTowardComplement(const lw::Color& foreground, uint16_t blendAmount, bool rgbOnly)
    {
        const lw::Color complement = complementColor(foreground, rgbOnly);
        lw::Color result{};
        result['R'] = interpolateUnitU16(foreground['R'], complement['R'], blendAmount);
        result['G'] = interpolateUnitU16(foreground['G'], complement['G'], blendAmount);
        result['B'] = interpolateUnitU16(foreground['B'], complement['B'], blendAmount);
        result['C'] = interpolateUnitU16(foreground['C'], complement['C'], blendAmount);
        result['W'] = interpolateUnitU16(foreground['W'], complement['W'], blendAmount);
        return result;
    }
};

} // namespace lumalink::effects
