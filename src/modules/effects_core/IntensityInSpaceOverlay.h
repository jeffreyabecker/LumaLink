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

    explicit IntensityInSpaceOverlay(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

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

        palette.update(1);

        const auto options = EffectsHelper::samplingOptionsForRender(settings_, pixels.size());
        const auto sampler =
            lw::colors::palettes::TransitionSampler<Color, EffectsHelper::PixelViewSampler,
                                                    EffectsHelper::BackgroundColorSampler, ProgressSampler, uint16_t>(
                EffectsHelper::PixelViewSampler(pixels),
                EffectsHelper::BackgroundColorSampler(palette, settings_.backgroundMode, options),
                ProgressSampler(makeWaveformSettings(), settings_.phaseTimeMs, pixels.size(), frameNumber));

        for (std::size_t index = 0; index < pixels.size(); ++index)
        {
            pixels[index] = sampler(index);
        }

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
            return phaseTimeMs == 0U ? 0U : WaveformEngine::computeCyclePhaseU16(frameNumber, phaseTimeMs);
        }

        WaveformEngine::WaveFormSampler sampler_;
        std::size_t pixelCount_ = 0U;
        uint16_t animatedPhase_ = 0U;
    };

    struct ParameterSettings
    {
        uint32_t phaseTimeMs = 0;
        uint16_t phaseOffsetFraction = 0U;
        uint16_t phaseSkew = WaveformEngine::SymmetricPhaseSkewU16;
        uint16_t minimumLevel = 13107U;
        uint16_t maximumLevel = WaveformEngine::UnitIntervalMax;
        WaveformEngine::Waveform waveform = WaveformEngine::Waveform::Sine;
        EffectsHelper::BackgroundMode backgroundMode = EffectsHelper::BackgroundMode::Black;
        lw::colors::palettes::PaletteSampleOptions<Color> samplingOptions = makeDefaultSampleOptions();
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<Color> makeDefaultSampleOptions()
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
            .phaseOffsetFraction = settings_.phaseOffsetFraction,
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

        return WaveformEngine::scaleRatioToU16(static_cast<uint32_t>(index), static_cast<uint32_t>(pixelCount));
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render