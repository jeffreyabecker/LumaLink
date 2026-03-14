#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/ColorMath.h"
#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/EffectsHelper.h"

namespace PicoLED::Render
{

class FillEffect : public BaseEffect
{
  public:
    static constexpr uint32_t AnimationTimeScaleMs = 64;
    static constexpr uint32_t SyncTypeCode = 0x46494C4Cu;

    explicit FillEffect(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        settings_ = EffectsHelper::applySettingsFromParameters(parameters, settings_);
    }

  protected:
    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette, uint32_t frameNumber) override
    {
        palette.update(1);

        if (pixels.size() == 0)
        {
            return defaultFrameDelayMs();
        }

        const size_t phaseOffset = computeAnimatedPaletteIndex(frameNumber, settings_.phaseRate);
        if (settings_.travelRate == 0)
        {
            (void)lw::colors::palettes::samplePalette(
                palette, phaseOffset, pixels, EffectsHelper::samplingOptionsForRender(settings_, pixels.size()));
            return defaultFrameDelayMs();
        }
        (void)EffectsHelper::writeEffectSamples<FillEffectSampler>(pixels, palette, frameNumber, settings_);

        return defaultFrameDelayMs();
    }

  private:
    using BackgroundMode = EffectsHelper::BackgroundMode;

    struct ParameterSettings
    {
        uint8_t phaseRate = 0;
        uint8_t travelRate = 0;
        float edgeSoftness = 0.15f;
        BackgroundMode backgroundMode = BackgroundMode::Fill;
        lw::colors::palettes::PaletteSampleOptions<Color> samplingOptions = makeDefaultSampleOptions();
        bool scalePalette = false;
    };

    class FillEffectSampler
    {
      public:
        FillEffectSampler(RuntimePaletteInterface& palette, const size_t pixelCount, const uint32_t frameNumber,
                          const ParameterSettings& settings, lw::colors::palettes::PaletteSampleOptions<Color> options)
            : _paletteFrom(palette, options, FillEffect::computeAnimatedPaletteIndex(frameNumber, settings.phaseRate)),
              _paletteTo(palette, settings.backgroundMode, options,
                         computeBackgroundAccentPaletteIndex(
                             FillEffect::computeAnimatedPaletteIndex(frameNumber, settings.phaseRate)),
                         computeBackgroundPaletteFillOffset(
                             FillEffect::computeAnimatedPaletteIndex(frameNumber, settings.phaseRate),
                             FillEffect::computeAnimatedPaletteIndex(frameNumber, settings.travelRate))),
              _pixelCount(pixelCount),
              _seamPosition(
                  static_cast<float>(FillEffect::computeAnimatedPaletteIndex(frameNumber, settings.travelRate)) /
                  255.0f),
              _halfSoftness(settings.edgeSoftness * 0.5f)
        {
        }

        Color operator()(size_t paletteIndex) const
        {
            const Color from = _paletteFrom(paletteIndex);
            const Color to = _paletteTo(paletteIndex);
            return lw::linearBlend(from, to, computeBlendAmount(computePixelPosition(paletteIndex)));
        }

      private:
        [[nodiscard]] static size_t computeBackgroundAccentPaletteIndex(const size_t phaseOffset)
        {
            return (phaseOffset + 128u) & 0xFFu;
        }

        [[nodiscard]] static size_t computeBackgroundPaletteFillOffset(const size_t phaseOffset,
                                                                       const size_t travelOffset)
        {
            return (phaseOffset + travelOffset + 128u) & 0xFFu;
        }

        [[nodiscard]] float computePixelPosition(const size_t paletteIndex) const
        {
            if (_pixelCount <= 1)
            {
                return 0.0f;
            }

            return static_cast<float>(paletteIndex) / static_cast<float>(_pixelCount - 1);
        }

        [[nodiscard]] float computeBlendAmount(const float pixelPosition) const
        {
            if (_halfSoftness <= 0.0f)
            {
                return pixelPosition >= _seamPosition ? 1.0f : 0.0f;
            }

            const float lowerBound = std::clamp(_seamPosition - _halfSoftness, 0.0f, 1.0f);
            const float upperBound = std::clamp(_seamPosition + _halfSoftness, 0.0f, 1.0f);
            if (pixelPosition <= lowerBound)
            {
                return 0.0f;
            }

            if (pixelPosition >= upperBound)
            {
                return 1.0f;
            }

            if (upperBound <= lowerBound)
            {
                return pixelPosition >= _seamPosition ? 1.0f : 0.0f;
            }

            const float normalized = (pixelPosition - lowerBound) / (upperBound - lowerBound);
            return normalized * normalized * (3.0f - (2.0f * normalized));
        }

        const lw::colors::palettes::SinglePaletteSampler<Color> _paletteFrom;
        const EffectsHelper::BackgroundColorSampler _paletteTo;
        size_t _pixelCount = 0;
        float _seamPosition = 0.0f;
        float _halfSoftness = 0.0f;
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<Color> makeDefaultSampleOptions()
    {
        lw::colors::palettes::PaletteSampleOptions<Color> options;
        options.wrapMode = lw::colors::palettes::WrapMode::Circular;
        options.blendMode = lw::colors::palettes::BlendMode::Linear;
        return options;
    }

    [[nodiscard]] static size_t computeAnimatedPaletteIndex(const uint32_t frameNumber, const uint8_t rate)
    {
        if (rate == 0)
        {
            return 0;
        }

        const uint64_t scaled = (static_cast<uint64_t>(frameNumber) * static_cast<uint64_t>(rate)) /
                                static_cast<uint64_t>(AnimationTimeScaleMs);
        return static_cast<size_t>(scaled & 0xFFu);
    }

    ParameterSettings settings_{};
};

} // namespace PicoLED::Render