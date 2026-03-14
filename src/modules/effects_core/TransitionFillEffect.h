#pragma once

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/ColorMath.h"
#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace PicoLED::Render
{

// Shared travelling seam effect used by wipe-like motion families.
//
// The effect samples the active palette as the foreground field and blends
// toward a configurable background field after the travelling seam.
// Derived effects choose whether the seam resets at the end or bounces back.
class TransitionFillEffect : public BaseEffect
{
  protected:
    using BackgroundMode = EffectsHelper::BackgroundMode;

    explicit TransitionFillEffect(const bool bounceRefill, const BackgroundMode defaultBackgroundMode,
                                  const uint32_t defaultFrameDelayMs = 16)
        : BaseEffect(defaultFrameDelayMs)
    {
        settings_.bounceRefill = bounceRefill;
        settings_.backgroundMode = defaultBackgroundMode;
    }

  public:
    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        settings_ = EffectsHelper::applySettingsFromParameters(parameters, settings_);
    }

    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette, uint32_t frameNumber) override
    {
        palette.update(1);

        if (pixels.size() == 0U)
        {
            return defaultFrameDelayMs();
        }

        (void)EffectsHelper::writeEffectSamples<TransitionFillSampler>(pixels, palette, frameNumber, settings_);
        return defaultFrameDelayMs();
    }

  private:
    struct ParameterSettings
    {
                // Time for the seam to cross the segment once. Sweep-style effects use
                // the same duration for each leg of the out-and-back motion.
        uint32_t travelTimeMs = 1000;

                // Width of the blended transition band around the seam. Zero produces a
                // hard edge, larger values soften the handoff between foreground and
                // background.
        float edgeSoftness = 0.0f;

                // Selects the field revealed after the seam passes each pixel.
        BackgroundMode backgroundMode = BackgroundMode::Black;

                // When true, the seam travels to the end of the segment and then
                // returns, refilling back toward the background state.
        bool bounceRefill = false;
        lw::colors::palettes::PaletteSampleOptions<Color> samplingOptions = makeDefaultSampleOptions();
        bool scalePalette = false;
    };

    class TransitionFillSampler
    {
      public:
        TransitionFillSampler(RuntimePaletteInterface& palette, const size_t pixelCount, const uint32_t frameNumber,
                              const ParameterSettings& settings,
                              const lw::colors::palettes::PaletteSampleOptions<Color>& options)
            : foreground_(palette, options, 0),
              background_(palette, settings.backgroundMode, options, computeAccentPaletteIndex(), 0),
              pixelCount_(pixelCount), seamPosition_(EffectsHelper::computeTravelBlendState(
                                                         frameNumber, settings.travelTimeMs, settings.bounceRefill)
                                                         .seamPosition),
              halfSoftness_(settings.edgeSoftness * 0.5f)
        {
        }

        [[nodiscard]] Color operator()(const size_t paletteIndex) const
        {
            const Color foreground = foreground_(paletteIndex);
            const Color background = background_(paletteIndex);
            // Blend amount represents how far past the seam this pixel is, so
            // 0 keeps the foreground and 1 fully switches to the background.
            return lw::linearBlend(foreground, background, computeBlendAmount(computePixelPosition(paletteIndex)));
        }

      private:
        [[nodiscard]] static constexpr size_t computeAccentPaletteIndex() { return 128U; }

        [[nodiscard]] float computePixelPosition(const size_t paletteIndex) const
        {
            if (pixelCount_ <= 1U)
            {
                return 0.0f;
            }

            return static_cast<float>(paletteIndex) / static_cast<float>(pixelCount_ - 1U);
        }

        [[nodiscard]] float computeBlendAmount(const float pixelPosition) const
        {
            if (seamPosition_ >= 1.0f)
            {
                return 0.0f;
            }

            if (halfSoftness_ <= 0.0f)
            {
                return pixelPosition >= seamPosition_ ? 1.0f : 0.0f;
            }

            const float lowerBound = std::clamp(seamPosition_ - halfSoftness_, 0.0f, 1.0f);
            const float upperBound = std::clamp(seamPosition_ + halfSoftness_, 0.0f, 1.0f);

            if (pixelPosition <= lowerBound)
            {
                return 0.0f;
            }

            if (pixelPosition >= upperBound)
            {
                return 1.0f;
            }

            if (upperBound <= lowerBound)
            {
                return pixelPosition >= seamPosition_ ? 1.0f : 0.0f;
            }

            const float normalized = (pixelPosition - lowerBound) / (upperBound - lowerBound);
            return normalized * normalized * (3.0f - (2.0f * normalized));
        }

        const lw::colors::palettes::SinglePaletteSampler<Color> foreground_;
        const EffectsHelper::BackgroundColorSampler background_;
        size_t pixelCount_ = 0U;
        float seamPosition_ = 1.0f;
        float halfSoftness_ = 0.0f;
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<Color> makeDefaultSampleOptions()
    {
        lw::colors::palettes::PaletteSampleOptions<Color> options;
        options.wrapMode = lw::colors::palettes::WrapMode::Circular;
        options.blendMode = lw::colors::palettes::BlendMode::Linear;
        return options;
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render