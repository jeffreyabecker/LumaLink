#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"
#include "modules/effects_core/firmware/effects/WaveformEngine.h"

namespace lumalink::render
{

class IntensityInSpaceOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x4949534Fu;
    static constexpr float DefaultDriftDurationSeconds = 8.0f;

    IntensityInSpaceOverlay() = default;

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    [[nodiscard]] uint32_t computeScheduleHint(const EffectRenderingContext&) const override
    {
        return effects_helper::computeRateBasedScheduleHint(settings_.driftRate);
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

        const auto options = makeSamplingOptions();
        const auto sampler =
            lw::colors::palettes::TransitionSampler<lw::Color, effects_helper::PixelViewSampler,
                                                    effects_helper::BackgroundColorSampler, ProgressSampler, uint16_t>(
                effects_helper::PixelViewSampler(pixels),
                effects_helper::BackgroundColorSampler(palette, settings_.backgroundMode, options),
                ProgressSampler(makeWaveformSettings(), settings_.driftRate, pixels.size(), timingContext));

        (void)lw::colors::palettes::writeSampleRange(sampler, pixels);
    }

  private:
    class ProgressSampler
    {
      public:
        ProgressSampler(const waveform_engine::Settings& settings, const effects_helper::rendering_rate_t driftRate,
                        const std::size_t pixelCount, const EffectRenderingContext& timingContext)
            : sampler_(makeSpatialWaveformSettings(settings)), pixelCount_(pixelCount),
              animatedPhase_(computeAnimatedPhase(timingContext, driftRate))
        {
        }

        [[nodiscard]] waveform_engine::waveform_value_t operator()(const size_t index) const
        {
            return sampler_(static_cast<size_t>(static_cast<waveform_engine::waveform_value_t>(
                computeSpatialPhase(index, pixelCount_) + animatedPhase_)));
        }

      private:
        [[nodiscard]] static waveform_engine::Settings
        makeSpatialWaveformSettings(const waveform_engine::Settings& settings)
        {
            return settings;
        }

        [[nodiscard]] static waveform_engine::waveform_value_t
        computeAnimatedPhase(const EffectRenderingContext& timingContext,
                             const effects_helper::rendering_rate_t driftRate)
        {
            return driftRate == 0 ? 0U : effects_helper::computeTickCyclePhaseU16(timingContext, driftRate);
        }

        waveform_engine::WaveFormSampler sampler_;
        std::size_t pixelCount_ = 0U;
        waveform_engine::waveform_value_t animatedPhase_ = 0U;
    };

    struct ParameterSettings
    {
        effects_helper::rendering_rate_t driftRate =
            effects_helper::rateFromCycleDurationSeconds(DefaultDriftDurationSeconds);
        // Closed unit interval in 0..65535 where 65535 is one full spatial cycle.
        waveform_engine::waveform_value_t phaseOffsetFraction = 0U;
        // Closed unit interval in 0..65535 where 32768 is the symmetric midpoint.
        waveform_engine::waveform_value_t phaseSkew = waveform_engine::SymmetricPhaseSkewValue;
        // Closed unit interval in 0..65535 for the waveform output floor.
        waveform_engine::waveform_value_t minimumLevel = 13107U;
        // Closed unit interval in 0..65535 for the waveform output ceiling.
        waveform_engine::waveform_value_t maximumLevel = waveform_engine::UnitIntervalMax;
        waveform_engine::Waveform waveform = waveform_engine::Waveform::Sine;
        effects_helper::BackgroundMode backgroundMode = effects_helper::BackgroundMode::Black;
        uint32_t paletteStep = effects_helper::DefaultPaletteStep;
    };

    class IntensityInSpaceOverlayParameterSettingsApplicator
        : public effects_helper::DynamicSettingsApplicator<ParameterSettings>
    {
      public:
        IntensityInSpaceOverlayParameterSettingsApplicator()
            : effects_helper::DynamicSettingsApplicator<ParameterSettings>(makeApplicators())
        {
        }

      private:
        [[nodiscard]] static effects_helper::ParameterApplicatorMap<ParameterSettings> makeApplicators()
        {
            return effects_helper::ParameterApplicatorBuilder<ParameterSettings>()
                .addCycleDurationValue(effects_helper::DriftRateParameterId,
                                       [](ParameterSettings& settings, const effects_helper::rendering_rate_t value)
                                       { settings.driftRate = value; })
                .addWaveformFractionValue(effects_helper::PhaseOffsetFractionParameterId,
                                          [](ParameterSettings& settings, const uint16_t value)
                                          { settings.phaseOffsetFraction = value; })
                .addWaveformSettingsApplicators()
                .addEnumValue(effects_helper::BackgroundModeParameterId,
                              std::span<const std::pair<std::string_view, effects_helper::BackgroundMode>>(
                                  effects_helper::BackgroundModeMapping),
                              effects_helper::BackgroundMode::Fill,
                              [](ParameterSettings& settings, const effects_helper::BackgroundMode value)
                              { settings.backgroundMode = value; })
                .addParsedValue<uint32_t>(effects_helper::PaletteStepParameterId, &effects_helper::readPaletteStepValue,
                                          [](ParameterSettings& settings, const uint32_t value)
                                          { settings.paletteStep = value; })
                .build();
        }
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<lw::Color> makeSamplingOptions()
    {
        return effects_helper::makeDefaultSampleOptions();
    }

    [[nodiscard]] waveform_engine::Settings makeWaveformSettings() const
    {
        return waveform_engine::Settings{
            .waveform = settings_.waveform,
            .phaseOffsetFraction = static_cast<uint16_t>(0U - settings_.phaseOffsetFraction),
            .phaseSkew = settings_.phaseSkew,
            .minimumLevel = settings_.minimumLevel,
            .maximumLevel = settings_.maximumLevel,
        };
    }

    [[nodiscard]] static waveform_engine::waveform_value_t computeSpatialPhase(const std::size_t index,
                                                                               const std::size_t pixelCount)
    {
        if (pixelCount <= 1U)
        {
            return 0U;
        }

        return effects_helper::scaleRatioToU16(static_cast<uint32_t>(index), static_cast<uint32_t>(pixelCount));
    }

    IntensityInSpaceOverlayParameterSettingsApplicator parameterSettingsApplicator_{};
    ParameterSettings settings_{};
};

} // namespace lumalink::render