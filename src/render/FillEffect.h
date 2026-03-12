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
#include "render/FillEffectParameters.h"

namespace PicoLED::Render
{

class FillEffect : public BaseEffect
{
  public:
    static constexpr uint32_t AnimationTimeScaleMs = 64;

    explicit FillEffect(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        settings_ = EffectParmeterHelper::fillSettingsFromParameters(parameters, settings_);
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
        const auto sampleOptions = makePaletteSampleOptions();
        if (settings_.travelRate == 0)
        {
            (void)lw::colors::palettes::samplePalette(palette, phaseOffset, pixels, sampleOptions);
            return defaultFrameDelayMs();
        }

        auto sampler = FillEffectSampler(palette, pixels.size(), frameNumber, settings_, sampleOptions);
        auto sampleRange = lw::colors::palettes::PaletteSampleRangeT<Color, FillEffectSampler, lw::IndexRange>(
            sampler, lw::IndexRange::fromCount(pixels.size()));

        writeSampleRange(sampleRange, pixels);

        return defaultFrameDelayMs();
    }

  private:
    using BackgroundMode = EffectParmeterHelper::BackgroundMode;

    struct ParameterSettings
    {
        uint8_t phaseRate = 0;
        uint8_t travelRate = 0;
        float edgeSoftness = 0.15f;
        BackgroundMode backgroundMode = BackgroundMode::PaletteFill;
        lw::colors::palettes::WrapMode wrapMode = lw::colors::palettes::WrapMode::Circular;
        lw::colors::palettes::BlendMode blendMode = lw::colors::palettes::BlendMode::Linear;
    };

    class BackgroundColorSampler
    {
      public:
        BackgroundColorSampler(const lw::colors::palettes::IPalette<Color>& palette, const size_t phaseOffset,
                               const size_t travelOffset, BackgroundMode backgroundMode,
                               lw::colors::palettes::PaletteSampleOptions<Color> options)
            : _palette(palette), _backgroundOffset((phaseOffset + travelOffset + 128u) & 0xFFu),
              _backgroundMode(backgroundMode), _options(options)
        {
            if (_backgroundMode == BackgroundMode::PaletteAccent)
            {
                _backgroundColor = lw::colors::palettes::samplePaletteAt<Color>(_palette.stops(),
                                                                                (phaseOffset + 128u) & 0xFFu, _options);
            }
        }

        Color operator()(size_t paletteIndex) const
        {
            if (_backgroundMode != BackgroundMode::PaletteFill)
            {
                return _backgroundColor;
            }
            return lw::colors::palettes::samplePaletteAt<Color>(_palette.stops(), _backgroundOffset + paletteIndex,
                                                                _options);
        }

      private:
        const lw::colors::palettes::IPalette<Color>& _palette;
        size_t _backgroundOffset;
        Color _backgroundColor{};
        BackgroundMode _backgroundMode = BackgroundMode::PaletteFill;
        lw::colors::palettes::PaletteSampleOptions<Color> _options;
    };
    class FillEffectSampler
    {
      public:
        FillEffectSampler(RuntimePaletteInterface& palette, const size_t pixelCount, const uint32_t frameNumber,
                          const ParameterSettings& settings, lw::colors::palettes::PaletteSampleOptions<Color> options)
            : _paletteFrom(palette, options, FillEffect::computeAnimatedPaletteIndex(frameNumber, settings.phaseRate)),
              _paletteTo(palette, FillEffect::computeAnimatedPaletteIndex(frameNumber, settings.phaseRate),
                         FillEffect::computeAnimatedPaletteIndex(frameNumber, settings.travelRate),
                         settings.backgroundMode, options),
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
        const BackgroundColorSampler _paletteTo;
        size_t _pixelCount = 0;
        float _seamPosition = 0.0f;
        float _halfSoftness = 0.0f;
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<Color> makeDefaultSampleOptions() { return {}; }

    [[nodiscard]] lw::colors::palettes::PaletteSampleOptions<Color> makePaletteSampleOptions() const
    {
        lw::colors::palettes::PaletteSampleOptions<Color> options = makeDefaultSampleOptions();
        options.wrapMode = settings_.wrapMode;
        options.blendMode = settings_.blendMode;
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