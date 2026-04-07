#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace LumaLink::Render
{

class FillEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x46494C4Cu;
    static constexpr float DefaultScrollDurationSeconds = 10.0f;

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
    void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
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
        EffectsHelper::rendering_rate_t scrollRate =
            EffectsHelper::rateFromCycleDurationSeconds(DefaultScrollDurationSeconds);
        lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptions =
            EffectsHelper::makeDefaultSampleOptions();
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
            return EffectsHelper::ParameterApplicatorBuilder<ParameterSettings>()
                .addCycleDurationValue(EffectsHelper::ScrollRateParameterId,
                                       [](ParameterSettings& settings, const EffectsHelper::rendering_rate_t value)
                                       { settings.scrollRate = value; })
                .addEnumValue(EffectsHelper::WrapModeParameterId,
                              std::span<const std::pair<std::string_view, lw::colors::palettes::WrapMode>>(
                                  EffectsHelper::WrapModeMapping),
                              lw::colors::palettes::WrapMode::Circular,
                              [](ParameterSettings& settings, const lw::colors::palettes::WrapMode value)
                              { settings.samplingOptions.wrapMode = value; })
                .addEnumValue(EffectsHelper::BlendModeParameterId,
                              std::span<const std::pair<std::string_view, lw::colors::palettes::BlendMode>>(
                                  EffectsHelper::BlendModeMapping),
                              lw::colors::palettes::BlendMode::Linear,
                              [](ParameterSettings& settings, const lw::colors::palettes::BlendMode value)
                              { settings.samplingOptions.blendMode = value; })
                .addBoolValue(EffectsHelper::ScalePaletteParameterId,
                              [](ParameterSettings& settings, const bool value) { settings.scalePalette = value; })
                .addParsedValue<uint32_t>(EffectsHelper::PaletteStepParameterId, &EffectsHelper::readPaletteStepValue,
                                          [](ParameterSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
    };

    FillEffectParameterSettingsApplicator parameterSettingsApplicator_{};
    ParameterSettings settings_{};
};

} // namespace LumaLink::Render