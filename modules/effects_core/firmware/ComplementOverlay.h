#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace LumaLink::Render
{

class ComplementOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x434D504Fu;
    static constexpr float DefaultBlendAmount = 1.0f;
    static constexpr bool DefaultRgbOnly = true;

    ComplementOverlay() = default;

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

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
    struct ParameterSettings
    {
        uint16_t blendAmount = EffectsHelper::sanitizeUnitIntervalU16(DefaultBlendAmount);
        bool rgbOnly = DefaultRgbOnly;
        uint32_t paletteStep = EffectsHelper::DefaultPaletteStep;
    };

    class ComplementOverlayParameterSettingsApplicator
        : public EffectsHelper::DynamicSettingsApplicator<ParameterSettings>
    {
      public:
        ComplementOverlayParameterSettingsApplicator()
            : EffectsHelper::DynamicSettingsApplicator<ParameterSettings>(makeApplicators())
        {
        }

      private:
        [[nodiscard]] static EffectsHelper::ParameterApplicatorMap<ParameterSettings> makeApplicators()
        {
            return EffectsHelper::ParameterApplicatorBuilder<ParameterSettings>()
                .addUnitIntervalValue(EffectsHelper::BlendAmountParameterId,
                                      [](ParameterSettings& settings, const uint16_t value)
                                      { settings.blendAmount = value; })
                .addBoolValue(EffectsHelper::RgbOnlyParameterId,
                              [](ParameterSettings& settings, const bool value) { settings.rgbOnly = value; })
                .addParsedValue<uint32_t>(EffectsHelper::PaletteStepParameterId, &EffectsHelper::readPaletteStepValue,
                                          [](ParameterSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
    };

    [[nodiscard]] static lw::Color complementColor(const lw::Color& color, const bool rgbOnly)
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

    [[nodiscard]] static lw::Color blendTowardComplement(const lw::Color& foreground, const uint16_t blendAmount,
                                                         const bool rgbOnly)
    {
        const lw::Color complement = complementColor(foreground, rgbOnly);
        lw::Color result{};
        result['R'] = EffectsHelper::interpolateUnitU16(foreground['R'], complement['R'], blendAmount);
        result['G'] = EffectsHelper::interpolateUnitU16(foreground['G'], complement['G'], blendAmount);
        result['B'] = EffectsHelper::interpolateUnitU16(foreground['B'], complement['B'], blendAmount);
        result['C'] = EffectsHelper::interpolateUnitU16(foreground['C'], complement['C'], blendAmount);
        result['W'] = EffectsHelper::interpolateUnitU16(foreground['W'], complement['W'], blendAmount);
        return result;
    }

    ComplementOverlayParameterSettingsApplicator parameterSettingsApplicator_{};
    ParameterSettings settings_{};
};

} // namespace LumaLink::Render