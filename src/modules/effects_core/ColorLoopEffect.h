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

// Full-field palette scroll effect.
//
// Each pixel samples the active palette with a shared animated phase offset,
// so the whole segment cycles through palette space together rather than
// moving a seam across the strip.
class ColorLoopEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x434C4F4Fu;
    static constexpr float DefaultScrollDurationSeconds = 6.0f;

    ColorLoopEffect() = default;

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    [[nodiscard]] uint32_t computeScheduleHint(const EffectRenderingContext&) const override
    {
        return EffectsHelper::computeRateBasedScheduleHint(settings_.scrollRate);
    }

    void setParameters(const EffectParameterSet& parameters, EffectRenderingContext& context) override
    {
        settings_ = parameterSettingsApplicator_.apply(parameters, context, settings_);
    }

  protected:
    void renderEffect(PixelView& pixels, RuntimePaletteInterface& palette,
                      const EffectRenderingContext& timingContext) override
    {
        palette.update(settings_.paletteStep);

        if (pixels.size() == 0U)
        {
            return;
        }

        auto sampler =
            ColorLoopSampler(palette, pixels.size(), timingContext, settings_, samplingOptionsForRender(pixels.size()));
        (void)lw::colors::palettes::writeSampleRange(sampler, pixels);
    }

  private:
    struct ParameterSettings
    {
        // Internal fixed-point rate for one full rotation through palette space.
        // Zero freezes the loop at the current offset.
        EffectsHelper::rendering_rate_t scrollRate =
            EffectsHelper::rateFromCycleDurationSeconds(DefaultScrollDurationSeconds);

        // Starting point within the palette expressed as a closed unit
        // interval in 0..65535 across the full palette span.
        uint16_t phaseOffsetFraction = 0U;
        bool scalePalette = false;
        uint32_t paletteStep = EffectsHelper::DefaultPaletteStep;
    };

    class ColorLoopEffectParameterSettingsApplicator
        : public EffectsHelper::DynamicSettingsApplicator<ParameterSettings>
    {
      public:
        ColorLoopEffectParameterSettingsApplicator()
            : EffectsHelper::DynamicSettingsApplicator<ParameterSettings>(makeApplicators())
        {
        }

      private:
        [[nodiscard]] static EffectsHelper::ParameterApplicatorMap<ParameterSettings> makeApplicators()
        {
            return EffectsHelper::ParameterApplicatorBuilder<ParameterSettings>()
                .addCycleDurationValue(EffectsHelper::ScrollRateParameterId,
                                       [](ParameterSettings& settings, const EffectsHelper::rendering_rate_t value)
                                       { settings.scrollRate = value; })
                .addUnitIntervalValue(EffectsHelper::PhaseOffsetFractionParameterId,
                                      [](ParameterSettings& settings, const uint16_t value)
                                      { settings.phaseOffsetFraction = value; })
                .addBoolValue(EffectsHelper::ScalePaletteParameterId,
                              [](ParameterSettings& settings, const bool value) { settings.scalePalette = value; })
                .addParsedValue<uint32_t>(EffectsHelper::PaletteStepParameterId, &EffectsHelper::readPaletteStepValue,
                                          [](ParameterSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
    };

    class ColorLoopSampler
    {
      public:
        ColorLoopSampler(RuntimePaletteInterface& palette, const size_t, const EffectRenderingContext& timingContext,
                         const ParameterSettings& settings,
                         const lw::colors::palettes::PaletteSampleOptions<Color>& options)
            : palette_(palette), options_(options),
              phaseIndex_(EffectsHelper::computeTickPalettePhaseIndex(timingContext, settings.scrollRate,
                                                                      settings.phaseOffsetFraction))
        {
        }

        [[nodiscard]] Color operator()(const size_t paletteIndex) const
        {
            return lw::colors::palettes::samplePaletteAt<Color>(palette_.stops(), phaseIndex_ + paletteIndex, options_);
        }

      private:
        const RuntimePaletteInterface& palette_;
        lw::colors::palettes::PaletteSampleOptions<Color> options_{};
        size_t phaseIndex_ = 0U;
    };

    [[nodiscard]] lw::colors::palettes::PaletteSampleOptions<Color>
    samplingOptionsForRender(const size_t pixelCount) const
    {
        auto options = EffectsHelper::makeDefaultSampleOptions();
        options.scaledSampleCount = settings_.scalePalette ? pixelCount : 0U;
        return options;
    }

    ColorLoopEffectParameterSettingsApplicator parameterSettingsApplicator_{};
    ParameterSettings settings_{};
};

} // namespace PicoLED::Render