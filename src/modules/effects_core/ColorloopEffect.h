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

// Full-field palette scroll effect.
//
// Each pixel samples the active palette with a shared animated phase offset,
// so the whole segment cycles through palette space together rather than
// moving a seam across the strip.
class ColorloopEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x434C4F4Fu;

    explicit ColorloopEffect(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        settings_ = EffectsHelper::applySettingsFromParameters(parameters, settings_);
    }

  protected:
    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette, uint32_t frameNumber) override
    {
        palette.update(1);

        if (pixels.size() == 0U)
        {
            return defaultFrameDelayMs();
        }

        (void)EffectsHelper::writeEffectSamples<ColorloopSampler>(pixels, palette, frameNumber, settings_);
        return defaultFrameDelayMs();
    }

  private:
    struct ParameterSettings
    {
        // Time for one full rotation through palette space. Zero freezes the
        // loop at the current offset.
        uint32_t phaseTimeMs = 1000;

        // Starting point within the palette expressed as a normalized fraction
        // of the full palette span.
        float phaseOffsetFraction = 0.0f;

        // Controls desaturation toward white. One keeps the sampled palette
        // color unchanged; zero produces a fully white output.
        float blendAmount = 1.0f;
        lw::colors::palettes::PaletteSampleOptions<Color> samplingOptions = makeDefaultSampleOptions();
        bool scalePalette = false;
    };

    class ColorloopSampler
    {
      public:
        ColorloopSampler(RuntimePaletteInterface& palette, const size_t, const uint32_t frameNumber,
                         const ParameterSettings& settings,
                         const lw::colors::palettes::PaletteSampleOptions<Color>& options)
            : palette_(palette), options_(options),
              phaseIndex_(EffectsHelper::computePalettePhaseIndex(frameNumber, settings.phaseTimeMs,
                                                                  settings.phaseOffsetFraction)),
              blendAmount_(std::clamp(settings.blendAmount, 0.0f, 1.0f))
        {
        }

        [[nodiscard]] Color operator()(const size_t paletteIndex) const
        {
            const Color sampled =
                lw::colors::palettes::samplePaletteAt<Color>(palette_.stops(), phaseIndex_ + paletteIndex, options_);
            if (blendAmount_ >= 1.0f)
            {
                return sampled;
            }

            const Color white{Color::MaxComponent, Color::MaxComponent, Color::MaxComponent, Color::MaxComponent,
                              Color::MaxComponent};
            // Lower blend amounts mix the sampled color toward white to match
            // the intended "color richness" control surface.
            return lw::linearBlendUnitFloat(white, sampled, blendAmount_);
        }

      private:
        const RuntimePaletteInterface& palette_;
        lw::colors::palettes::PaletteSampleOptions<Color> options_{};
        size_t phaseIndex_ = 0U;
        float blendAmount_ = 1.0f;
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