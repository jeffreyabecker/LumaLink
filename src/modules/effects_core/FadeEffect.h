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
        uint32_t cycleTimeMs = 1000;
        float blendAmount = 1.0f;
        BackgroundMode backgroundMode = BackgroundMode::Fill;
        Waveform waveform = Waveform::Sine;
        lw::colors::palettes::PaletteSampleOptions<Color> samplingOptions = {};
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
            return lw::linearBlend(background_(paletteIndex), foreground_(paletteIndex), fadeAmount_);
        }

      private:
        [[nodiscard]] static constexpr size_t computeAccentPaletteIndex() { return 128; }

        [[nodiscard]] static float computeFadeAmount(const uint32_t frameNumber, const ParameterSettings& settings)
        {
            if (settings.blendAmount <= 0.0f)
            {
                return 0.0f;
            }

            if (settings.cycleTimeMs == 0)
            {
                return settings.blendAmount;
            }

            const float cyclePhase =
                static_cast<float>(frameNumber % settings.cycleTimeMs) / static_cast<float>(settings.cycleTimeMs);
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
        const EffectsHelper::BackgroundColorSampler background_;
        float fadeAmount_ = 1.0f;
    };

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render