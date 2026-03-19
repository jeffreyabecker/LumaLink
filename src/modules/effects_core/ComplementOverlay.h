#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace PicoLED::Render
{

class ComplementOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x434D504Fu;
    static constexpr float DefaultBlendAmount = 1.0f;
    static constexpr bool DefaultRgbOnly = true;

    explicit ComplementOverlay(const uint32_t defaultScheduleHintTicks = BaseEffect::DefaultScheduleHintTicks)
        : BaseEffect(defaultScheduleHintTicks)
    {
    }

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        settings_ = EffectsHelper::applySettingsFromParameters(parameters, settings_);
    }

  protected:
    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette,
                          const EffectTimingContext& timingContext) override
    {
        (void)timingContext;
        EffectsHelper::updatePalette(palette, settings_);

        if (pixels.size() == 0U)
        {
            return defaultScheduleHintTicks();
        }

        if (settings_.blendAmount == 0U)
        {
            return defaultScheduleHintTicks();
        }

        for (size_t index = 0; index < pixels.size(); ++index)
        {
            pixels[index] = blendTowardComplement(pixels[index], settings_.blendAmount, settings_.rgbOnly);
        }

        return defaultScheduleHintTicks();
    }

  private:
    struct ParameterSettings
    {
        uint16_t blendAmount = EffectsHelper::sanitizeUnitIntervalU16(DefaultBlendAmount);
        bool rgbOnly = DefaultRgbOnly;
        uint32_t paletteStep = EffectsHelper::DefaultPaletteStep;
    };

    [[nodiscard]] static Color complementColor(const Color& color, const bool rgbOnly)
    {
        Color result{};
        result['R'] = static_cast<Color::ComponentType>(Color::MaxComponent - color['R']);
        result['G'] = static_cast<Color::ComponentType>(Color::MaxComponent - color['G']);
        result['B'] = static_cast<Color::ComponentType>(Color::MaxComponent - color['B']);
        result['C'] = rgbOnly ? color['C'] : static_cast<Color::ComponentType>(Color::MaxComponent - color['C']);
        result['W'] = rgbOnly ? color['W'] : static_cast<Color::ComponentType>(Color::MaxComponent - color['W']);
        return result;
    }

    [[nodiscard]] static Color blendTowardComplement(const Color& foreground, const uint16_t blendAmount,
                                                     const bool rgbOnly)
    {
        const Color complement = complementColor(foreground, rgbOnly);
        Color result{};
        result['R'] = EffectsHelper::interpolateUnitU16(foreground['R'], complement['R'], blendAmount);
        result['G'] = EffectsHelper::interpolateUnitU16(foreground['G'], complement['G'], blendAmount);
        result['B'] = EffectsHelper::interpolateUnitU16(foreground['B'], complement['B'], blendAmount);
        result['C'] = EffectsHelper::interpolateUnitU16(foreground['C'], complement['C'], blendAmount);
        result['W'] = EffectsHelper::interpolateUnitU16(foreground['W'], complement['W'], blendAmount);
        return result;
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render