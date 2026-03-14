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

        // Controls desaturation toward white in 16-bit unit space. 65535 keeps
        // the sampled palette color unchanged; zero produces a fully white output.
        uint16_t blendAmount = 65535U;
        lw::colors::palettes::PaletteSampleOptions<Color> samplingOptions = makeDefaultSampleOptions();
        bool scalePalette = false;
    };

    class ColorloopSampler
    {
      public:
        ColorloopSampler(RuntimePaletteInterface& palette, const size_t, const uint32_t frameNumber,
                         const ParameterSettings& settings,
                         const lw::colors::palettes::PaletteSampleOptions<Color>& options)
            : colorSampler_(palette, options,
                            EffectsHelper::computePalettePhaseIndex(frameNumber, settings.phaseTimeMs,
                                                                    settings.phaseOffsetFraction)),
              sampler_(lw::colors::palettes::ConstantSampler<Color>(whiteColor()), colorSampler_,
                       lw::colors::palettes::ConstantSampler<uint16_t>(settings.blendAmount))
        {
        }

        [[nodiscard]] Color operator()(const size_t paletteIndex) const { return sampler_(paletteIndex); }

      private:
        class PalettePhaseSampler
        {
          public:
            PalettePhaseSampler(RuntimePaletteInterface& palette,
                                const lw::colors::palettes::PaletteSampleOptions<Color>& options,
                                const size_t phaseIndex)
                : palette_(palette), options_(options), phaseIndex_(phaseIndex)
            {
            }

            [[nodiscard]] Color operator()(const size_t paletteIndex) const
            {
                return lw::colors::palettes::samplePaletteAt<Color>(palette_.stops(), phaseIndex_ + paletteIndex,
                                                                    options_);
            }

          private:
            const RuntimePaletteInterface& palette_;
            lw::colors::palettes::PaletteSampleOptions<Color> options_{};
            size_t phaseIndex_ = 0U;
        };

        using BlendSampler =
            lw::colors::palettes::TransitionSampler<Color, lw::colors::palettes::ConstantSampler<Color>,
                                                    PalettePhaseSampler,
                                                    lw::colors::palettes::ConstantSampler<uint16_t>, uint16_t>;

        [[nodiscard]] static constexpr Color whiteColor()
        {
            return Color{Color::MaxComponent, Color::MaxComponent, Color::MaxComponent, Color::MaxComponent,
                         Color::MaxComponent};
        }

        PalettePhaseSampler colorSampler_;
        BlendSampler sampler_;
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