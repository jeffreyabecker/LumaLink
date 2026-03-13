#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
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
    static constexpr uint32_t AnimationTimeScaleMs = 64;

    explicit FadeEffect(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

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
        uint8_t cycleRate = 96;
        float blendAmount = 1.0f;
        BackgroundMode backgroundMode = BackgroundMode::PaletteFill;
        Waveform waveform = Waveform::Sine;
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
                    lw::colors::palettes::samplePaletteAt<Color>(palette_.stops(), AccentPaletteIndex, options_);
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
        static constexpr size_t AccentPaletteIndex = 128;

        const lw::colors::palettes::IPalette<Color>& palette_;
        BackgroundMode backgroundMode_ = BackgroundMode::PaletteFill;
        Color backgroundColor_{};
        lw::colors::palettes::PaletteSampleOptions<Color> options_{};
    };

    class ForegroundColorSampler
    {
      public:
        ForegroundColorSampler(const lw::colors::palettes::IPalette<Color>& palette,
                               lw::colors::palettes::PaletteSampleOptions<Color> options)
            : foregroundColor_(
                  lw::colors::palettes::samplePaletteAt<Color>(palette.stops(), AccentPaletteIndex, options))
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
            : foreground_(palette, options), background_(palette, settings.backgroundMode, options),
              fadeAmount_(computeFadeAmount(frameNumber, settings))
        {
        }

        [[nodiscard]] Color operator()(const size_t paletteIndex) const
        {
            return lw::linearBlend(background_(paletteIndex), foreground_(paletteIndex), fadeAmount_);
        }

      private:
        [[nodiscard]] static float computeFadeAmount(const uint32_t frameNumber, const ParameterSettings& settings)
        {
            if (settings.blendAmount <= 0.0f)
            {
                return 0.0f;
            }

            if (settings.cycleRate == 0)
            {
                return settings.blendAmount;
            }

            const float cyclePhase =
                static_cast<float>(FadeEffect::computeAnimatedPaletteIndex(frameNumber, settings.cycleRate)) / 256.0f;
            const float envelope = computeWaveformEnvelope(cyclePhase, settings.waveform);
            return std::clamp(envelope * settings.blendAmount, 0.0f, 1.0f);
        }

        [[nodiscard]] static float computeWaveformEnvelope(const float cyclePhase, const Waveform waveform)
        {
            const float normalizedPhase = cyclePhase - std::floor(cyclePhase);

            switch (waveform)
            {
                case Waveform::Triangle:
                    return 2.0f * std::abs(normalizedPhase - 0.5f);

                case Waveform::Saw:
                    return 1.0f - normalizedPhase;

                case Waveform::Pulse:
                    return normalizedPhase < 0.5f ? 1.0f : 0.0f;

                case Waveform::EasedBreathe:
                {
                    const float triangle = 2.0f * std::abs(normalizedPhase - 0.5f);
                    return triangle * triangle * triangle * (triangle * ((triangle * 6.0f) - 15.0f) + 10.0f);
                }

                case Waveform::Sine:
                default:
                    return 0.5f * (1.0f + std::cos(normalizedPhase * 2.0f * std::numbers::pi_v<float>));
            }
        }

        const ForegroundColorSampler foreground_;
        const BackgroundColorSampler background_;
        float fadeAmount_ = 1.0f;
    };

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