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
    static constexpr uint32_t DefaultPhaseTimeMs = 8415;

    explicit IntensityInSpaceOverlay(const uint32_t defaultFrameDelayMs = BaseEffect::DefaultFrameDelayMs)
        : BaseEffect(defaultFrameDelayMs)
    {
    }

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        settings_ = EffectsHelper::applySettingsFromParameters(parameters, settings_);
    }

  protected:
    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette, const uint32_t frameNumber) override
    {
        if (pixels.size() == 0U)
        {
            return defaultFrameDelayMs();
        }

        EffectsHelper::updatePalette(palette, settings_);

        const auto options = makeSamplingOptions();
        const auto sampler =
            lw::colors::palettes::TransitionSampler<Color, EffectsHelper::PixelViewSampler,
                                                    EffectsHelper::BackgroundColorSampler, ProgressSampler, uint16_t>(
                EffectsHelper::PixelViewSampler(pixels),
                EffectsHelper::BackgroundColorSampler(palette, settings_.backgroundMode, options),
                ProgressSampler(makeWaveformSettings(), settings_.phaseTimeMs, pixels.size(), frameNumber));

        (void)lw::colors::palettes::writeSampleRange(sampler, pixels);

        return defaultFrameDelayMs();
    }

  private:
    class ProgressSampler
    {
      public:
        ProgressSampler(const WaveformEngine::Settings& settings, const uint32_t phaseTimeMs,
                        const std::size_t pixelCount, const uint32_t frameNumber)
            : sampler_(makeSpatialWaveformSettings(settings)), pixelCount_(pixelCount),
              animatedPhase_(computeAnimatedPhase(frameNumber, phaseTimeMs))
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
            WaveformEngine::Settings samplerSettings = settings;
            samplerSettings.cycleTimeMs = 65536U;
            return samplerSettings;
        }

        [[nodiscard]] static uint16_t computeAnimatedPhase(const uint32_t frameNumber, const uint32_t phaseTimeMs)
        {
            return phaseTimeMs == 0U ? 0U : EffectsHelper::computeCyclePhaseU16(frameNumber, phaseTimeMs);
        }

        WaveformEngine::WaveFormSampler sampler_;
        std::size_t pixelCount_ = 0U;
        uint16_t animatedPhase_ = 0U;
    };

    struct ParameterSettings
    {
        uint32_t phaseTimeMs = DefaultPhaseTimeMs;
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
            .cycleTimeMs = 65536U,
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