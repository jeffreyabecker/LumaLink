#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"
#include "render/BaseEffect.h"

namespace lumalink::render
{

class FillEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x46494C4Cu;
    static constexpr float DefaultScrollDurationSeconds = 10.0f;

    FillEffect() = default;

    uint32_t typeCode() const override { return SyncTypeCode; }

    uint32_t computeScheduleHint(const EffectRenderingContext&) const override
    {
        return effects_helper::computeRateBasedScheduleHint(settings_.scrollRate);
    }

    void setParameters(const EffectParameterSet& parameters, EffectRenderingContext& context) override
    {
        settings_ = parameterSettingsApplicator_.apply(parameters, context, settings_);
    }

  protected:
    void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                      const EffectRenderingContext& timingContext) override
    {
        const uint32_t paletteStep = settings_.scrollRate.isZero() ? 0U : settings_.paletteStep;
        palette.update(paletteStep);

        if (pixels.size() == 0)
        {
            return;
        }

        const size_t phaseOffset =
            effects_helper::computeTickPalettePhaseIndex(timingContext, settings_.scrollRate, uint16_t{0U});
        (void)lw::colors::palettes::samplePalette(palette, static_cast<size_t>(phaseOffset), pixels,
                                                  effects_helper::samplingOptionsForRender(settings_, pixels.size()));
    }

  private:
    struct ParameterSettings
    {
        effects_helper::rendering_rate_t scrollRate =
            effects_helper::rateFromCycleDurationSeconds(DefaultScrollDurationSeconds);
        lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptions =
            effects_helper::makeDefaultSampleOptions();
        bool scalePalette = false;
        uint32_t paletteStep = effects_helper::DefaultPaletteStep;
    };

    class FillEffectParameterSettingsApplicator : public effects_helper::DynamicSettingsApplicator<ParameterSettings>
    {
      public:
        FillEffectParameterSettingsApplicator()
            : effects_helper::DynamicSettingsApplicator<ParameterSettings>(makeApplicators())
        {
        }

      private:
        static effects_helper::ParameterApplicatorMap<ParameterSettings> makeApplicators()
        {
            return effects_helper::ParameterApplicatorBuilder<ParameterSettings>()
                .addCycleDurationValue(effects_helper::ScrollRateParameterId,
                                       [](ParameterSettings& settings, const effects_helper::rendering_rate_t value)
                                       { settings.scrollRate = value; })
                .addEnumValue(effects_helper::WrapModeParameterId,
                              std::span<const std::pair<std::string_view, lw::colors::palettes::WrapMode>>(
                                  effects_helper::WrapModeMapping),
                              lw::colors::palettes::WrapMode::Circular,
                              [](ParameterSettings& settings, const lw::colors::palettes::WrapMode value)
                              { settings.samplingOptions.wrapMode = value; })
                .addEnumValue(effects_helper::BlendModeParameterId,
                              std::span<const std::pair<std::string_view, lw::colors::palettes::BlendMode>>(
                                  effects_helper::BlendModeMapping),
                              lw::colors::palettes::BlendMode::Linear,
                              [](ParameterSettings& settings, const lw::colors::palettes::BlendMode value)
                              { settings.samplingOptions.blendMode = value; })
                .addBoolValue(effects_helper::ScalePaletteParameterId,
                              [](ParameterSettings& settings, const bool value) { settings.scalePalette = value; })
                .addParsedValue<uint32_t>(effects_helper::PaletteStepParameterId, &effects_helper::readPaletteStepValue,
                                          [](ParameterSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
    };

    FillEffectParameterSettingsApplicator parameterSettingsApplicator_{};
    ParameterSettings settings_{};
};

} // namespace lumalink::render