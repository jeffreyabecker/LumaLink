#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Generators.h"
#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace PicoLED::Render
{

class BlinkEffect : public BaseEffect
{
  public:
    static constexpr uint32_t AnimationTimeScaleMs = 64;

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

        (void)EffectsHelper::writeEffectSamples<BlinkEffectSampler>(pixels, palette, frameNumber, settings_,
                                                                    makePaletteSampleOptions());
        return defaultFrameDelayMs();
    }

  private:
    using BackgroundMode = EffectsHelper::BackgroundMode;
    using ColorMode = EffectsHelper::ColorMode;

    struct ParameterSettings
    {
        uint8_t cycleRate = 96;
        float litFraction = 0.5f;
        ColorMode colorMode = ColorMode::Palette;
        BackgroundMode backgroundMode = BackgroundMode::Off;
    };

    class BackgroundColorSampler
    {
      public:
        BackgroundColorSampler(const lw::colors::palettes::IPalette<Color>& palette,
                               const BackgroundMode backgroundMode,
                               lw::colors::palettes::PaletteSampleOptions<Color> options)
            : palette_(palette), backgroundMode_(backgroundMode), options_(options)
        {
            if (backgroundMode_ == BackgroundMode::PaletteAccent)
            {
                backgroundColor_ =
                    lw::colors::palettes::samplePaletteAt<Color>(palette_.stops(), PaletteAccentIndex, options_);
            }
        }

        [[nodiscard]] Color operator()(const size_t paletteIndex) const
        {
            if (backgroundMode_ == BackgroundMode::Off)
            {
                return {};
            }

            if (backgroundMode_ == BackgroundMode::PaletteAccent)
            {
                return backgroundColor_;
            }

            return lw::colors::palettes::samplePaletteAt<Color>(palette_.stops(), paletteIndex, options_);
        }

      private:
        static constexpr size_t PaletteAccentIndex = 128;

        const lw::colors::palettes::IPalette<Color>& palette_;
        BackgroundMode backgroundMode_ = BackgroundMode::Off;
        Color backgroundColor_{};
        lw::colors::palettes::PaletteSampleOptions<Color> options_;
    };

    class ForegroundColorSampler
    {
      public:
        ForegroundColorSampler(RuntimePaletteInterface& palette, const uint32_t frameNumber,
                               const ParameterSettings& settings,
                               lw::colors::palettes::PaletteSampleOptions<Color> options)
            : paletteModeSampler_(palette, options, 0), colorMode_(settings.colorMode), options_(options),
              rainbowPalette_(
                  RainbowStopCount, 1.0f, 1.0f,
                  static_cast<uint8_t>(BlinkEffect::computeAnimatedPaletteIndex(frameNumber, settings.cycleRate)))
        {
            if (colorMode_ == ColorMode::PaletteAccent)
            {
                accentColor_ =
                    lw::colors::palettes::samplePaletteAt<Color>(palette.stops(), PaletteAccentIndex, options_);
            }
        }

        [[nodiscard]] Color operator()(const size_t paletteIndex) const
        {
            switch (colorMode_)
            {
                case ColorMode::PaletteAccent:
                    return accentColor_;

                case ColorMode::RainbowTime:
                    return lw::colors::palettes::samplePaletteAt<Color>(rainbowPalette_.stops(), paletteIndex,
                                                                        options_);

                case ColorMode::Palette:
                default:
                    return paletteModeSampler_(paletteIndex);
            }
        }

      private:
        static constexpr size_t PaletteAccentIndex = 128;
        static constexpr std::size_t RainbowStopCount = 16;

        lw::colors::palettes::SinglePaletteSampler<Color> paletteModeSampler_;
        ColorMode colorMode_ = ColorMode::Palette;
        Color accentColor_{};
        lw::colors::palettes::PaletteSampleOptions<Color> options_;
        lw::colors::palettes::RainbowPaletteGenerator<Color> rainbowPalette_;
    };

    class BlinkEffectSampler
    {
      public:
        BlinkEffectSampler(RuntimePaletteInterface& palette, const size_t, const uint32_t frameNumber,
                           const ParameterSettings& settings, lw::colors::palettes::PaletteSampleOptions<Color> options)
            : foreground_(palette, frameNumber, settings, options),
              background_(palette, settings.backgroundMode, options),
              cyclePhase_(BlinkEffect::computeAnimatedPaletteIndex(frameNumber, settings.cycleRate)),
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

        const ForegroundColorSampler foreground_;
        const BackgroundColorSampler background_;
        size_t cyclePhase_ = 0;
        uint16_t litThreshold_ = 128;
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<Color> makePaletteSampleOptions() { return {}; }

    [[nodiscard]] static size_t computeAnimatedPaletteIndex(const uint32_t frameNumber, const uint8_t rate)
    {
        if (rate == 0)
        {
            return 0;
        }

        const uint64_t scaled = (static_cast<uint64_t>(frameNumber) * static_cast<uint64_t>(rate)) /
                                static_cast<uint64_t>(AnimationTimeScaleMs);
        return static_cast<size_t>(scaled & 0xFFu);
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render