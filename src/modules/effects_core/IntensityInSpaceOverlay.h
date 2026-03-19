#pragma once

#include <cstddef>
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

class IntensityInSpaceOverlay : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x4949534Fu;
    static constexpr uint32_t DefaultPhaseRate = 218; // ≈ 10-second phase cycle at 30 FPS (65536 / 300 ticks)

    explicit IntensityInSpaceOverlay(const uint32_t defaultScheduleHintTicks = BaseEffect::DefaultScheduleHintTicks)
        : BaseEffect(defaultScheduleHintTicks)
    {
    }

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        settings_ = EffectsHelper::applySettingsFromParameters(parameters, settings_);
    }

  protected:
    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette,
                          const EffectTimingContext& timingContext) override
    {
        if (pixels.size() == 0U)
        {
            return defaultScheduleHintTicks();
        }

        EffectsHelper::updatePalette(palette, settings_);

        const auto options = makeSamplingOptions();
        const auto sampler =
            lw::colors::palettes::TransitionSampler<Color, EffectsHelper::PixelViewSampler,
                                                    EffectsHelper::BackgroundColorSampler, ProgressSampler, uint16_t>(
                EffectsHelper::PixelViewSampler(pixels),
                EffectsHelper::BackgroundColorSampler(palette, settings_.backgroundMode, options),
                ProgressSampler(makeWaveformSettings(), settings_.phaseRate, pixels.size(), timingContext));

        (void)lw::colors::palettes::writeSampleRange(sampler, pixels);

        return defaultScheduleHintTicks();
    }

  private:
    class ProgressSampler
    {
      public:
        ProgressSampler(const WaveformEngine::Settings& settings, const uint32_t phaseRate,
                        const std::size_t pixelCount, const EffectTimingContext& timingContext)
            : sampler_(makeSpatialWaveformSettings(settings)), pixelCount_(pixelCount),
              animatedPhase_(computeAnimatedPhase(timingContext, phaseRate))
        {
        }

        [[nodiscard]] uint16_t operator()(const size_t index) const
        {
            return sampler_(
                static_cast<size_t>(static_cast<uint16_t>(computeSpatialPhase(index, pixelCount_) + animatedPhase_)));
        }

      private:
        [[nodiscard]] static WaveformEngine::Settings
        makeSpatialWaveformSettings(const WaveformEngine::Settings& settings)
        {
            return settings;
        }

        [[nodiscard]] static uint16_t computeAnimatedPhase(const EffectTimingContext& timingContext,
                                                           const uint32_t phaseRate)
        {
            return phaseRate == 0U ? 0U : EffectsHelper::computeTickCyclePhaseU16(timingContext, phaseRate);
        }

        WaveformEngine::WaveFormSampler sampler_;
        std::size_t pixelCount_ = 0U;
        uint16_t animatedPhase_ = 0U;
    };

    struct ParameterSettings
    {
        uint32_t phaseRate = DefaultPhaseRate;
        // Closed unit interval in 0..65535 where 65535 is one full spatial cycle.
        uint16_t phaseOffsetFraction = 0U;
        // Closed unit interval in 0..65535 where 32768 is the symmetric midpoint.
        uint16_t phaseSkew = WaveformEngine::SymmetricPhaseSkewU16;
        // Closed unit interval in 0..65535 for the waveform output floor.
        uint16_t minimumLevel = 13107U;
        // Closed unit interval in 0..65535 for the waveform output ceiling.
        uint16_t maximumLevel = WaveformEngine::UnitIntervalMax;
        WaveformEngine::Waveform waveform = WaveformEngine::Waveform::Sine;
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
            .waveform = settings_.waveform,
            .phaseOffsetFraction = static_cast<uint16_t>(0U - settings_.phaseOffsetFraction),
            .phaseSkew = settings_.phaseSkew,
            .minimumLevel = settings_.minimumLevel,
            .maximumLevel = settings_.maximumLevel,
        };
    }

    [[nodiscard]] static uint16_t computeSpatialPhase(const std::size_t index, const std::size_t pixelCount)
    {
        if (pixelCount <= 1U)
        {
            return 0U;
        }

        return EffectsHelper::scaleRatioToU16(static_cast<uint32_t>(index), static_cast<uint32_t>(pixelCount));
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render