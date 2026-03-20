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
        uint32_t scrollRate = DefaultPhaseRate * EffectsHelper::RateQ5Scale;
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
        using ParameterApplicator =
            std::function<void(const EffectParameterValue&, EffectRenderingContext&, ParameterSettings&)>;

        [[nodiscard]] static std::map<std::string_view, ParameterApplicator> makeApplicators()
        {
            return {
                {EffectsHelper::ScrollRateParameterId, &applyScrollRate},
                {EffectsHelper::WrapModeParameterId, &applyWrapMode},
                {EffectsHelper::BlendModeParameterId, &applyBlendMode},
                {EffectsHelper::ScalePaletteParameterId, &applyScalePalette},
                {EffectsHelper::PaletteStepParameterId, &applyPaletteStep},
            };
        }

        static void applyScrollRate(const EffectParameterValue& value, EffectRenderingContext&,
                                    ParameterSettings& settings)
        {
            if (const int32_t* iv = std::get_if<int32_t>(&value))
            {
                settings.scrollRate = EffectsHelper::rateToQ5(EffectsHelper::sanitizeTickCount(*iv));
            }
            else if (const float* fv = std::get_if<float>(&value))
            {
                settings.scrollRate = EffectsHelper::floatToRateQ5(*fv);
            }
        }

        static void applyWrapMode(const EffectParameterValue& value, EffectRenderingContext&,
                                  ParameterSettings& settings)
        {
            if (const std::string* concreteValue = std::get_if<std::string>(&value))
            {
                settings.samplingOptions.wrapMode = EffectsHelper::parseWrapMode(*concreteValue);
            }
        }

        static void applyBlendMode(const EffectParameterValue& value, EffectRenderingContext&,
                                   ParameterSettings& settings)
        {
            if (const std::string* concreteValue = std::get_if<std::string>(&value))
            {
                settings.samplingOptions.blendMode = EffectsHelper::parseBlendMode(*concreteValue);
            }
        }

        static void applyScalePalette(const EffectParameterValue& value, EffectRenderingContext&,
                                      ParameterSettings& settings)
        {
            if (const bool* concreteValue = std::get_if<bool>(&value))
            {
                settings.scalePalette = *concreteValue;
            }
        }

        static void applyPaletteStep(const EffectParameterValue& value, EffectRenderingContext&,
                                     ParameterSettings& settings)
        {
            if (const int32_t* concreteValue = std::get_if<int32_t>(&value))
            {
                settings.paletteStep = EffectsHelper::sanitizePaletteStep(*concreteValue);
            }
        }
    };

    FillEffectParameterSettingsApplicator parameterSettingsApplicator_{};
    ParameterSettings settings_{};
};

} // namespace PicoLED::Render