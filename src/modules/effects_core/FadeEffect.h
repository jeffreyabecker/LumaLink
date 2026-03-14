#pragma once

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace PicoLED::Render
{

class FadeEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x46414445u;

    explicit FadeEffect(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        settings_ = EffectsHelper::applySettingsFromParameters(parameters, settings_);
    }

  protected:
    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette, uint32_t frameNumber) override
    {
        palette.update(1);

        if (pixels.size() == 0)
        {
            return defaultFrameDelayMs();
        }

        (void)EffectsHelper::writeEffectSamples<FadeEffectSampler>(pixels, palette, frameNumber, settings_);
        return defaultFrameDelayMs();
    }

  private:
    using BackgroundMode = EffectsHelper::BackgroundMode;
    using Waveform = EffectsHelper::Waveform;

    struct ParameterSettings
    {
        uint32_t cycleTimeMs = 1000;
        float blendAmount = 1.0f;
        BackgroundMode backgroundMode = BackgroundMode::Fill;
        Waveform waveform = Waveform::Sine;
        lw::colors::palettes::PaletteSampleOptions<Color> samplingOptions = {};
        bool scalePalette = false;
    };

    class ForegroundColorSampler
    {
      public:
        ForegroundColorSampler(const lw::colors::palettes::IPalette<Color>& palette, const size_t accentPaletteIndex,
                               lw::colors::palettes::PaletteSampleOptions<Color> options)
            : foregroundColor_(
                  lw::colors::palettes::samplePaletteAt<Color>(palette.stops(), accentPaletteIndex, options))
        {
        }

        [[nodiscard]] Color operator()(const size_t) const { return foregroundColor_; }

      private:
        static constexpr size_t AccentPaletteIndex = 128;

        Color foregroundColor_{};
    };

    class FadeEffectSampler
    {
      public:
        FadeEffectSampler(RuntimePaletteInterface& palette, const size_t, const uint32_t frameNumber,
                          const ParameterSettings& settings, lw::colors::palettes::PaletteSampleOptions<Color> options)
            : foreground_(palette, computeAccentPaletteIndex(), options),
              background_(palette, settings.backgroundMode, options, computeAccentPaletteIndex()),
              fadeAmount_(computeFadeAmount(frameNumber, settings))
        {
        }

        [[nodiscard]] Color operator()(const size_t paletteIndex) const
        {
            return blendColor(background_(paletteIndex), foreground_(paletteIndex), fadeAmount_);
        }

      private:
        [[nodiscard]] static constexpr size_t computeAccentPaletteIndex() { return 128; }

        [[nodiscard]] static uint16_t computeFadeAmount(const uint32_t frameNumber, const ParameterSettings& settings)
        {
            if (settings.blendAmount <= 0.0f)
            {
                return 0U;
            }

            return EffectsHelper::computeWaveformLevel(frameNumber, settings.cycleTimeMs, settings.waveform, 0.0f,
                                                       settings.blendAmount);
        }

        [[nodiscard]] static Color blendColor(const Color& background, const Color& foreground, const uint16_t amount)
        {
            return Color{
                EffectsHelper::interpolateUnitU16(background['R'], foreground['R'], amount),
                EffectsHelper::interpolateUnitU16(background['G'], foreground['G'], amount),
                EffectsHelper::interpolateUnitU16(background['B'], foreground['B'], amount),
                EffectsHelper::interpolateUnitU16(background['C'], foreground['C'], amount),
                EffectsHelper::interpolateUnitU16(background['W'], foreground['W'], amount),
            };
        }

        const ForegroundColorSampler foreground_;
        const EffectsHelper::BackgroundColorSampler background_;
        uint16_t fadeAmount_ = 65535U;
    };

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render