#pragma once

#include <cstdint>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace LumaLink::Render
{

// Full-field palette scroll effect.
//
// One palette color is sampled for each render pass using the animated phase
// offset, then written across the entire segment so color motion happens in
// time rather than across strip space.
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
    void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                      const EffectRenderingContext& timingContext) override
    {
        if (pixels.size() == 0U)
        {
            return;
        }

        palette.update(settings_.paletteStep);

        const lw::Color solidColor = sampleSolidColor(palette, timingContext, pixels.size());
        (void)lw::colors::palettes::writeSampleRange(lw::colors::palettes::ConstantSampler<lw::Color>(solidColor),
                                                     pixels);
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

    [[nodiscard]] lw::Color sampleSolidColor(RuntimePaletteInterface& palette,
                                             const EffectRenderingContext& timingContext, const size_t pixelCount) const
    {
        auto options = EffectsHelper::makeDefaultSampleOptions();
        options.scaledSampleCount = settings_.scalePalette ? pixelCount : 0U;

        const size_t phaseIndex = EffectsHelper::computeTickPalettePhaseIndex(timingContext, settings_.scrollRate,
                                                                              settings_.phaseOffsetFraction);
        return lw::colors::palettes::samplePaletteAt<lw::Color>(palette.stops(), phaseIndex, options);
    }

    ColorLoopEffectParameterSettingsApplicator parameterSettingsApplicator_{};
    ParameterSettings settings_{};
};

} // namespace LumaLink::Render