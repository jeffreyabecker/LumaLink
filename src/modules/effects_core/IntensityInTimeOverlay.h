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

    explicit IntensityInTimeOverlay(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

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
        const uint16_t progress = WaveformEngine::computeLevelU16(frameNumber, makeWaveformSettings());
        const auto sampler =
            lw::colors::palettes::TransitionSampler<Color, EffectsHelper::PixelViewSampler,
                                                    EffectsHelper::BackgroundColorSampler,
                                                    lw::colors::palettes::ConstantSampler<uint16_t>, uint16_t>(
                EffectsHelper::PixelViewSampler(pixels),
                EffectsHelper::BackgroundColorSampler(palette, settings_.backgroundMode, options),
                lw::colors::palettes::ConstantSampler<uint16_t>(progress));

        for (std::size_t index = 0; index < pixels.size(); ++index)
        {
            pixels[index] = sampler(index);
        }

        return defaultFrameDelayMs();
    }

  private:
    struct ParameterSettings
    {
        uint32_t cycleTimeMs = 1000;
        WaveformEngine::Waveform waveform = WaveformEngine::Waveform::Sine;
        uint16_t phaseOffsetFraction = 0U;
        uint16_t phaseSkew = WaveformEngine::SymmetricPhaseSkewU16;
        uint16_t minimumLevel = 0U;
        uint16_t maximumLevel = WaveformEngine::UnitIntervalMax;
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
            .cycleTimeMs = settings_.cycleTimeMs,
            .waveform = settings_.waveform,
            .phaseOffsetFraction = settings_.phaseOffsetFraction,
            .phaseSkew = settings_.phaseSkew,
            .minimumLevel = settings_.minimumLevel,
            .maximumLevel = settings_.maximumLevel,
        };
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render