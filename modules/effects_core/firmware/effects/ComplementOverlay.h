#pragma once

#include <LumaLinkJson.h>

#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "render/BaseEffect.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"

namespace lumalink::render
{

struct ComplementOverlaySettingsPublic
{
    float blendAmount;
    bool rgbOnly;
    uint32_t paletteStep;
};

struct ComplementOverlaySettingsNormalized
{
    uint16_t blendAmount;
    bool rgbOnly;
    uint32_t paletteStep;
};

using ComplementOverlaySettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"blendAmount", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"rgbOnly", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using ComplementOverlaySettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::passthrough<bool>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

struct ComplementOverlaySettings
{
    uint16_t blendAmount = effects_helper::sanitizeUnitIntervalU16(1.0f);
    bool rgbOnly = true;
    uint32_t paletteStep = effects_helper::DefaultPaletteStep;
};

class ComplementOverlaySettingsApplicator : public effects_helper::DynamicSettingsApplicator<ComplementOverlaySettings>
{
  public:
    ComplementOverlaySettingsApplicator()
        : effects_helper::DynamicSettingsApplicator<ComplementOverlaySettings>(makeApplicators())
    {
    }

  private:
    static effects_helper::ParameterApplicatorMap<ComplementOverlaySettings> makeApplicators()
    {
        return effects_helper::ParameterApplicatorBuilder<ComplementOverlaySettings>()
            .addUnitIntervalValue(effects_helper::BlendAmountParameterId,
                                  [](ComplementOverlaySettings& settings, const uint16_t value)
                                  { settings.blendAmount = value; })
            .addBoolValue(effects_helper::RgbOnlyParameterId,
                          [](ComplementOverlaySettings& settings, const bool value) { settings.rgbOnly = value; })
            .addParsedValue<uint32_t>(effects_helper::PaletteStepParameterId, &effects_helper::readPaletteStepValue,
                                      [](ComplementOverlaySettings& settings, const uint32_t value)
                                      { settings.paletteStep = value; })
            .build();
    }
};

class ComplementOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x434D504Fu;
    static constexpr float DefaultBlendAmount = 1.0f;
    static constexpr bool DefaultRgbOnly = true;

    ComplementOverlay() = default;

    uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const EffectParameterSet& parameters, EffectRenderingContext& context) override
    {
        settings_ = parameterSettingsApplicator_.apply(parameters, context, settings_);
    }

  protected:
    void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                      const EffectRenderingContext& timingContext) override
    {
        (void)timingContext;
        palette.update(settings_.paletteStep);

        if (pixels.size() == 0U)
        {
            return;
        }

        if (settings_.blendAmount == 0U)
        {
            return;
        }

        for (size_t index = 0; index < pixels.size(); ++index)
        {
            pixels[index] = blendTowardComplement(pixels[index], settings_.blendAmount, settings_.rgbOnly);
        }
    }

    private:
    ComplementOverlaySettingsApplicator parameterSettingsApplicator_{};
    ComplementOverlaySettings settings_{};

        static lw::Color complementColor(const lw::Color& color, const bool rgbOnly)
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

    static lw::Color blendTowardComplement(const lw::Color& foreground, const uint16_t blendAmount,
                                           const bool rgbOnly)
    {
        const lw::Color complement = complementColor(foreground, rgbOnly);
        lw::Color result{};
        result['R'] = effects_helper::interpolateUnitU16(foreground['R'], complement['R'], blendAmount);
        result['G'] = effects_helper::interpolateUnitU16(foreground['G'], complement['G'], blendAmount);
        result['B'] = effects_helper::interpolateUnitU16(foreground['B'], complement['B'], blendAmount);
        result['C'] = effects_helper::interpolateUnitU16(foreground['C'], complement['C'], blendAmount);
        result['W'] = effects_helper::interpolateUnitU16(foreground['W'], complement['W'], blendAmount);
        return result;
    }
};

} // namespace lumalink::render

template <> struct lumalink::json::traits::object_fields<lumalink::render::ComplementOverlaySettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::ComplementOverlaySettingsPublic::blendAmount,
        &lumalink::render::ComplementOverlaySettingsPublic::rgbOnly,
        &lumalink::render::ComplementOverlaySettingsPublic::paletteStep);
};