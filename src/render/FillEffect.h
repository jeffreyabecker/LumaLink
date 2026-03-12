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

namespace PicoLED::Render
{

class FillEffect : public BaseEffect
{
  public:
    static constexpr std::string_view PhaseRateParameterId = "phase_rate";
    static constexpr std::string_view TravelRateParameterId = "travel_rate";
    static constexpr std::string_view EdgeSoftnessParameterId = "edge_softness";
    static constexpr std::string_view BackgroundModeParameterId = "background_mode";
    static constexpr std::string_view WrapModeParameterId = "wrap_mode";
    static constexpr std::string_view BlendModeParameterId = "blend_mode";

    static constexpr std::string_view BackgroundModeOff = "off";
    static constexpr std::string_view BackgroundModePaletteFill = "palette_fill";
    static constexpr std::string_view BackgroundModePaletteAccent = "palette_accent";

    static constexpr std::string_view WrapModeClamp = "clamp";
    static constexpr std::string_view WrapModeCircular = "circular";
    static constexpr std::string_view WrapModeMirror = "mirror";
    static constexpr std::string_view WrapModeHoldFirst = "hold_first";
    static constexpr std::string_view WrapModeHoldLast = "hold_last";
    static constexpr std::string_view WrapModeBlackout = "blackout";

    static constexpr std::string_view BlendModeLinear = "linear";
    static constexpr std::string_view BlendModeNearest = "nearest";
    static constexpr std::string_view BlendModeStep = "step";
    static constexpr std::string_view BlendModeHoldMidpoint = "hold_midpoint";
    static constexpr std::string_view BlendModeSmoothstep = "smoothstep";
    static constexpr std::string_view BlendModeCubic = "cubic";
    static constexpr std::string_view BlendModeCosine = "cosine";
    static constexpr std::string_view BlendModeGammaLinear = "gamma_linear";
    static constexpr std::string_view BlendModeDitheredLinear = "dithered_linear";

    static constexpr uint32_t AnimationTimeScaleMs = 64;

    explicit FillEffect(const uint32_t defaultFrameDelayMs = 16) : BaseEffect(defaultFrameDelayMs) {}

    void setParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters) override
    {
        for (const auto& [parameterId, value] : parameters)
        {
            if (parameterId == PhaseRateParameterId)
            {
                if (const int32_t* concreteValue = std::get_if<int32_t>(&value))
                {
                    phaseRate_ = sanitizeByte(*concreteValue);
                }

                continue;
            }

            if (parameterId == TravelRateParameterId)
            {
                if (const int32_t* concreteValue = std::get_if<int32_t>(&value))
                {
                    travelRate_ = sanitizeByte(*concreteValue);
                }

                continue;
            }

            if (parameterId == EdgeSoftnessParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    edgeSoftness_ = sanitizeUnitInterval(*concreteValue);
                }

                continue;
            }

            if (parameterId == BackgroundModeParameterId)
            {
                if (const std::string* concreteValue = std::get_if<std::string>(&value))
                {
                    backgroundMode_ = parseBackgroundMode(*concreteValue);
                }

                continue;
            }

            if (parameterId == WrapModeParameterId)
            {
                if (const std::string* concreteValue = std::get_if<std::string>(&value))
                {
                    wrapMode_ = parseWrapMode(*concreteValue);
                }

                continue;
            }

            if (parameterId == BlendModeParameterId)
            {
                if (const std::string* concreteValue = std::get_if<std::string>(&value))
                {
                    blendMode_ = parseBlendMode(*concreteValue);
                }
            }
        }
    }

  protected:
    uint32_t renderEffect(PixelView& pixels, RuntimePaletteInterface& palette, uint32_t frameNumber) override
    {
        palette.update(1);

        if (pixels.size() == 0)
        {
            return defaultFrameDelayMs();
        }

        const size_t phaseOffset = computeAnimatedPaletteIndex(frameNumber, phaseRate_);
        const auto sampleOptions = makePaletteSampleOptions();
        if (travelRate_ == 0)
        {
            (void)lw::colors::palettes::samplePalette(palette, phaseOffset, pixels, sampleOptions);
            return defaultFrameDelayMs();
        }

        const size_t travelOffset = computeAnimatedPaletteIndex(frameNumber, travelRate_);
        const float seamPosition = static_cast<float>(travelOffset) / 255.0f;
        const float halfSoftness = edgeSoftness_ * 0.5f;
        const size_t backgroundOffset = (phaseOffset + travelOffset + 128u) & 0xFFu;
        const Color accentColor = samplePaletteColor(palette, (phaseOffset + 128u) & 0xFFu, sampleOptions);

        // const FillEffectSampler fillSampler(palette, pixels.size(), phaseOffset, travelOffset, backgroundMode_,
        //                                    halfSoftness, sampleOptions);

        for (size_t index = 0; index < pixels.size(); ++index)
        {
            const float pixelPosition =
                pixels.size() <= 1 ? 0.0f : static_cast<float>(index) / static_cast<float>(pixels.size() - 1);
            const float backgroundBlend = computeBlendAmount(pixelPosition, seamPosition, halfSoftness);
            const Color foregroundColor = samplePaletteColor(palette, phaseOffset + index, sampleOptions);
            const Color backgroundColor =
                sampleBackgroundColor(palette, backgroundOffset, accentColor, index, sampleOptions);
            pixels[index] = lw::linearBlend(foregroundColor, backgroundColor, backgroundBlend);
        }

        return defaultFrameDelayMs();
    }

  private:
    enum class BackgroundMode : uint8_t
    {
        Off,
        PaletteFill,
        PaletteAccent,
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
        FillEffectSampler(RuntimePaletteInterface& palette, const size_t pixelCount, const size_t phaseOffset,
                          const size_t travelOffset, const BackgroundMode backgroundMode, const float halfSoftness,
                          lw::colors::palettes::PaletteSampleOptions<Color> options)
            : _paletteFrom(palette, options, phaseOffset),
              _paletteTo(palette, phaseOffset, travelOffset, backgroundMode, options), _pixelCount(pixelCount),
              _seamPosition(static_cast<float>(travelOffset) / 255.0f), _halfSoftness(halfSoftness), _options(options)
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

        const lw::colors::palettes::detail::SinglePaletteSampler<Color> _paletteFrom;
        const BackgroundColorSampler _paletteTo;
        size_t _pixelCount = 0;
        float _seamPosition = 0.0f;
        float _halfSoftness = 0.0f;
        lw::colors::palettes::PaletteSampleOptions<Color> _options;
    };

    [[nodiscard]] static lw::colors::palettes::PaletteSampleOptions<Color> makeDefaultSampleOptions() { return {}; }

    [[nodiscard]] lw::colors::palettes::PaletteSampleOptions<Color> makePaletteSampleOptions() const
    {
        lw::colors::palettes::PaletteSampleOptions<Color> options = makeDefaultSampleOptions();
        options.wrapMode = wrapMode_;
        options.blendMode = blendMode_;
        return options;
    }

    [[nodiscard]] static uint8_t sanitizeByte(const int32_t value)
    {
        return static_cast<uint8_t>(std::clamp(value, int32_t{0}, int32_t{255}));
    }

    [[nodiscard]] static float sanitizeUnitInterval(const float value) { return std::clamp(value, 0.0f, 1.0f); }

    [[nodiscard]] static BackgroundMode parseBackgroundMode(const std::string_view value)
    {
        if (value == BackgroundModeOff)
        {
            return BackgroundMode::Off;
        }

        if (value == BackgroundModePaletteAccent)
        {
            return BackgroundMode::PaletteAccent;
        }

        return BackgroundMode::PaletteFill;
    }

    [[nodiscard]] static lw::colors::palettes::WrapMode parseWrapMode(const std::string_view value)
    {
        if (value == WrapModeClamp)
        {
            return lw::colors::palettes::WrapMode::Clamp;
        }

        if (value == WrapModeMirror)
        {
            return lw::colors::palettes::WrapMode::Mirror;
        }

        if (value == WrapModeHoldFirst)
        {
            return lw::colors::palettes::WrapMode::HoldFirst;
        }

        if (value == WrapModeHoldLast)
        {
            return lw::colors::palettes::WrapMode::HoldLast;
        }

        if (value == WrapModeBlackout)
        {
            return lw::colors::palettes::WrapMode::Blackout;
        }

        return lw::colors::palettes::WrapMode::Circular;
    }

    [[nodiscard]] static lw::colors::palettes::BlendMode parseBlendMode(const std::string_view value)
    {
        if (value == BlendModeNearest)
        {
            return lw::colors::palettes::BlendMode::Nearest;
        }

        if (value == BlendModeStep)
        {
            return lw::colors::palettes::BlendMode::Step;
        }

        if (value == BlendModeHoldMidpoint)
        {
            return lw::colors::palettes::BlendMode::HoldMidpoint;
        }

        if (value == BlendModeSmoothstep)
        {
            return lw::colors::palettes::BlendMode::Smoothstep;
        }

        if (value == BlendModeCubic)
        {
            return lw::colors::palettes::BlendMode::Cubic;
        }

        if (value == BlendModeCosine)
        {
            return lw::colors::palettes::BlendMode::Cosine;
        }

        if (value == BlendModeGammaLinear)
        {
            return lw::colors::palettes::BlendMode::GammaLinear;
        }

        if (value == BlendModeDitheredLinear)
        {
            return lw::colors::palettes::BlendMode::DitheredLinear;
        }

        return lw::colors::palettes::BlendMode::Linear;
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

    [[nodiscard]] static Color samplePaletteColor(RuntimePaletteInterface& palette, const size_t paletteIndex,
                                                  const lw::colors::palettes::PaletteSampleOptions<Color>& options)
    {
        std::array<Color, 1> sample{};
        (void)lw::colors::palettes::samplePalette(palette, paletteIndex, sample, options);
        return sample.front();
    }

    [[nodiscard]] Color sampleBackgroundColor(RuntimePaletteInterface& palette, const size_t backgroundOffset,
                                              const Color& accentColor, const size_t pixelIndex,
                                              const lw::colors::palettes::PaletteSampleOptions<Color>& options) const
    {
        switch (backgroundMode_)
        {
            case BackgroundMode::Off:
                return Color{};

            case BackgroundMode::PaletteFill:
                return samplePaletteColor(palette, backgroundOffset + pixelIndex, options);

            case BackgroundMode::PaletteAccent:
                return accentColor;
        }

        return Color{};
    }

    [[nodiscard]] static float computeBlendAmount(const float pixelPosition, const float seamPosition,
                                                  const float halfSoftness)
    {
        if (halfSoftness <= 0.0f)
        {
            return pixelPosition >= seamPosition ? 1.0f : 0.0f;
        }

        const float lowerBound = std::clamp(seamPosition - halfSoftness, 0.0f, 1.0f);
        const float upperBound = std::clamp(seamPosition + halfSoftness, 0.0f, 1.0f);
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
            return pixelPosition >= seamPosition ? 1.0f : 0.0f;
        }

        const float normalized = (pixelPosition - lowerBound) / (upperBound - lowerBound);
        return normalized * normalized * (3.0f - (2.0f * normalized));
    }

    uint8_t phaseRate_ = 0;
    uint8_t travelRate_ = 0;
    float edgeSoftness_ = 0.15f;
    BackgroundMode backgroundMode_ = BackgroundMode::PaletteFill;
    lw::colors::palettes::WrapMode wrapMode_ = lw::colors::palettes::WrapMode::Circular;
    lw::colors::palettes::BlendMode blendMode_ = lw::colors::palettes::BlendMode::Linear;
};

} // namespace PicoLED::Render