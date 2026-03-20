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

class FillEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x46494C4Cu;
    static constexpr uint32_t DefaultPhaseRate = 218; // ≈ 10-second palette cycle at 30 FPS (65536 / 300 ticks)

    FillEffect() = default;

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

        if (pixels.size() == 0)
        {
            return;
        }

        const size_t phaseOffset =
            EffectsHelper::computeTickPalettePhaseIndex(timingContext, settings_.scrollRate, uint16_t{0U});
        (void)lw::colors::palettes::samplePalette(palette, static_cast<size_t>(phaseOffset), pixels,
                                                  EffectsHelper::samplingOptionsForRender(settings_, pixels.size()));
    }

  private:
    struct ParameterSettings
    {
        EffectsHelper::rendering_rate_t scrollRate = DefaultPhaseRate * EffectsHelper::RateQ5Scale;
        lw::colors::palettes::PaletteSampleOptions<Color> samplingOptions = EffectsHelper::makeDefaultSampleOptions();
        bool scalePalette = false;
        uint32_t paletteStep = EffectsHelper::DefaultPaletteStep;
    };

    class FillEffectParameterSettingsApplicator : public EffectsHelper::DynamicSettingsApplicator<ParameterSettings>
    {
      public:
        FillEffectParameterSettingsApplicator()
            : EffectsHelper::DynamicSettingsApplicator<ParameterSettings>(makeApplicators())
        {
        }

      private:
        [[nodiscard]] static EffectsHelper::ParameterApplicatorMap<ParameterSettings> makeApplicators()
        {
            EffectsHelper::ParameterApplicatorMap<ParameterSettings> applicators;
            EffectsHelper::addRateApplicator(applicators, EffectsHelper::ScrollRateParameterId);
            EffectsHelper::addPaletteSamplingSettingsApplicators(applicators);
            return applicators;
        }
    };

    FillEffectParameterSettingsApplicator parameterSettingsApplicator_{};
    ParameterSettings settings_{};
};

} // namespace PicoLED::Render