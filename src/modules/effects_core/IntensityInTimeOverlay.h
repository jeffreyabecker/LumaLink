#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"
#include "render/WaveformEngine.h"

namespace PicoLED::Render
{

class IntensityInTimeOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x4949544Fu;
    static constexpr uint32_t DefaultCycleRate = 218; // ≈ 10-second waveform cycle at 30 FPS (65536 / 300 ticks)

    IntensityInTimeOverlay() = default;

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    [[nodiscard]] uint32_t computeScheduleHint(const EffectRenderingContext&) const override
    {
        return EffectsHelper::computeRateBasedScheduleHint(settings_.cycleRate);
    }

    void setParameters(const EffectParameterSet& parameters, EffectRenderingContext& context) override
    {
        settings_ = EffectsHelper::SettingsApplicator<ParameterSettings>(context).apply(parameters, settings_);
    }

  protected:
    void renderEffect(PixelView& pixels, RuntimePaletteInterface& palette,
                      const EffectRenderingContext& timingContext) override
    {
        if (pixels.size() == 0U)
        {
            return;
        }

        EffectsHelper::updatePalette(palette, settings_);

        const auto options = makeSamplingOptions();
        const uint16_t progress = WaveformEngine::computeLevelU16(timingContext, makeWaveformSettings());
        const auto sampler =
            lw::colors::palettes::TransitionSampler<Color, EffectsHelper::PixelViewSampler,
                                                    EffectsHelper::BackgroundColorSampler,
                                                    lw::colors::palettes::ConstantSampler<uint16_t>, uint16_t>(
                EffectsHelper::PixelViewSampler(pixels),
                EffectsHelper::BackgroundColorSampler(palette, settings_.backgroundMode, options),
                lw::colors::palettes::ConstantSampler<uint16_t>(progress));

        (void)lw::colors::palettes::writeSampleRange(sampler, pixels);
    }

  private:
    struct ParameterSettings
    {
        uint32_t cycleRate = DefaultCycleRate * EffectsHelper::RateQ5Scale;
        WaveformEngine::Waveform waveform = WaveformEngine::Waveform::Sine;
        // Closed unit interval in 0..65535 where 65535 is one full cycle.
        uint16_t phaseOffsetFraction = 0U;
        // Closed unit interval in 0..65535 where 32768 is the symmetric midpoint.
        uint16_t phaseSkew = WaveformEngine::SymmetricPhaseSkewU16;
        // Closed unit interval in 0..65535 for the waveform output floor.
        uint16_t minimumLevel = 0U;
        // Closed unit interval in 0..65535 for the waveform output ceiling.
        uint16_t maximumLevel = WaveformEngine::UnitIntervalMax;
        EffectsHelper::BackgroundMode backgroundMode = EffectsHelper::BackgroundMode::Black;
        uint32_t paletteStep = EffectsHelper::DefaultPaletteStep;
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<Color> makeSamplingOptions()
    {
        lw::colors::palettes::PaletteSampleOptions<Color> options;
        options.wrapMode = lw::colors::palettes::WrapMode::Circular;
        options.blendMode = lw::colors::palettes::BlendMode::Linear;
        return options;
    }

    [[nodiscard]] WaveformEngine::Settings makeWaveformSettings() const
    {
        return WaveformEngine::Settings{
            .cycleRate = settings_.cycleRate,
            .waveform = settings_.waveform,
            .phaseOffsetFraction = static_cast<uint16_t>(0U - settings_.phaseOffsetFraction),
            .phaseSkew = settings_.phaseSkew,
            .minimumLevel = settings_.minimumLevel,
            .maximumLevel = settings_.maximumLevel,
        };
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render