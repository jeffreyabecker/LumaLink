#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace PicoLED::Render
{

class BlinkEffect : public BaseEffect
{
  public:
    explicit BlinkEffect(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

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

        (void)EffectsHelper::writeEffectSamples<BlinkEffectSampler>(pixels, palette, frameNumber, settings_);
        return defaultFrameDelayMs();
    }

  private:
    using BackgroundMode = EffectsHelper::BackgroundMode;
    using ColorMode = EffectsHelper::ColorMode;

    struct ParameterSettings
    {
        uint32_t cycleTimeMs = 1000;
        float litFraction = 0.5f;
        ColorMode colorMode = ColorMode::Palette;
        BackgroundMode backgroundMode = BackgroundMode::Black;
        lw::colors::palettes::PaletteSampleOptions<Color> samplingOptions = {};
    };

    class BackgroundColorSampler
    {
      public:
        BackgroundColorSampler(const lw::colors::palettes::IPalette<Color>& palette,
                               const BackgroundMode backgroundMode,
                               lw::colors::palettes::PaletteSampleOptions<Color> options)
            : palette_(palette), backgroundMode_(backgroundMode), options_(options)
        {
            if (backgroundMode_ == BackgroundMode::White)
            {
                backgroundColor_ = Color{65535, 65535, 65535, 0, 0};
            }

            if (backgroundMode_ == BackgroundMode::PaletteAccent)
            {
                backgroundColor_ =
                    lw::colors::palettes::samplePaletteAt<Color>(palette_.stops(), PaletteAccentIndex, options_);
            }
        }

        [[nodiscard]] Color operator()(const size_t paletteIndex) const
        {
            if (backgroundMode_ == BackgroundMode::Black)
            {
                return {};
            }

            if (backgroundMode_ != BackgroundMode::PaletteFill)
            {
                return backgroundColor_;
            }

            return lw::colors::palettes::samplePaletteAt<Color>(palette_.stops(), paletteIndex, options_);
        }

      private:
        static constexpr size_t PaletteAccentIndex = 128;

        const lw::colors::palettes::IPalette<Color>& palette_;
        BackgroundMode backgroundMode_ = BackgroundMode::Black;
        Color backgroundColor_{};
        lw::colors::palettes::PaletteSampleOptions<Color> options_;
    };

    class ForegroundColorSampler
    {
      public:
        ForegroundColorSampler(RuntimePaletteInterface& palette, const uint32_t frameNumber,
                               const ParameterSettings& settings,
                               lw::colors::palettes::PaletteSampleOptions<Color> options)
            : paletteModeSampler_(palette, options, 0), colorMode_(settings.colorMode)
        {
            if (colorMode_ == ColorMode::PaletteAccent)
            {
                accentColor_ =
                    lw::colors::palettes::samplePaletteAt<Color>(palette.stops(), PaletteAccentIndex, options);
            }
        }

        [[nodiscard]] Color operator()(const size_t paletteIndex) const
        {
            switch (colorMode_)
            {
                case ColorMode::PaletteAccent:
                    return accentColor_;

                case ColorMode::Palette:
                default:
                    return paletteModeSampler_(paletteIndex);
            }
        }

      private:
        static constexpr size_t PaletteAccentIndex = 128;

        lw::colors::palettes::SinglePaletteSampler<Color> paletteModeSampler_;
        ColorMode colorMode_ = ColorMode::Palette;
        Color accentColor_{};
    };

    class BlinkEffectSampler
    {
      public:
        BlinkEffectSampler(RuntimePaletteInterface& palette, const size_t, const uint32_t frameNumber,
                           const ParameterSettings& settings, lw::colors::palettes::PaletteSampleOptions<Color> options)
            : foreground_(palette, frameNumber, settings, options),
              background_(palette, settings.backgroundMode, options),
              cyclePhase_(computeCyclePhase(frameNumber, settings.cycleTimeMs)),
              litThreshold_(computeLitThreshold(settings.litFraction))
        {
        }

        [[nodiscard]] Color operator()(const size_t paletteIndex) const
        {
            if (cyclePhase_ < litThreshold_)
            {
                return foreground_(paletteIndex);
            }

            return background_(paletteIndex);
        }

      private:
        [[nodiscard]] static uint16_t computeLitThreshold(const float litFraction)
        {
            const float clamped = std::clamp(litFraction, 0.0f, 1.0f);
            return static_cast<uint16_t>(clamped * 256.0f);
        }

        [[nodiscard]] static uint16_t computeCyclePhase(const uint32_t frameNumber, const uint32_t cycleTimeMs)
        {
            if (cycleTimeMs == 0)
            {
                return 0;
            }

            const float normalizedPhase =
                static_cast<float>(frameNumber % cycleTimeMs) / static_cast<float>(cycleTimeMs);
            return static_cast<uint16_t>(normalizedPhase * 256.0f);
        }

        const ForegroundColorSampler foreground_;
        const BackgroundColorSampler background_;
        uint16_t cyclePhase_ = 0;
        uint16_t litThreshold_ = 128;
    };

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render