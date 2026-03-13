#pragma once

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"

namespace PicoLED::Render::EffectsHelper
{

inline constexpr std::string_view PhaseRateParameterId = "phase_rate";
inline constexpr std::string_view TravelRateParameterId = "travel_rate";
inline constexpr std::string_view EdgeSoftnessParameterId = "edge_softness";
inline constexpr std::string_view CycleRateParameterId = "cycle_rate";
inline constexpr std::string_view CycleTimeMsParameterId = "cycle_time_ms";
inline constexpr std::string_view LitFractionParameterId = "lit_fraction";
inline constexpr std::string_view BlendAmountParameterId = "blend_amount";
inline constexpr std::string_view BackgroundModeParameterId = "background_mode";
inline constexpr std::string_view ColorModeParameterId = "color_mode";
inline constexpr std::string_view WaveformParameterId = "waveform";
inline constexpr std::string_view WrapModeParameterId = "wrap_mode";
inline constexpr std::string_view BlendModeParameterId = "blend_mode";

inline constexpr std::string_view BackgroundModeBlack = "black";
inline constexpr std::string_view BackgroundModeWhite = "white";
inline constexpr std::string_view BackgroundModePaletteFill = "palette_fill";
inline constexpr std::string_view BackgroundModePaletteAccent = "palette_accent";

inline constexpr std::string_view ColorModePalette = "palette";
inline constexpr std::string_view ColorModePaletteAccent = "palette_accent";

inline constexpr std::string_view WaveformSine = "sine";
inline constexpr std::string_view WaveformTriangle = "triangle";
inline constexpr std::string_view WaveformSaw = "saw";
inline constexpr std::string_view WaveformPulse = "pulse";
inline constexpr std::string_view WaveformEasedBreathe = "eased_breathe";

inline constexpr std::string_view WrapModeClamp = "clamp";
inline constexpr std::string_view WrapModeCircular = "circular";
inline constexpr std::string_view WrapModeMirror = "mirror";
inline constexpr std::string_view WrapModeHoldFirst = "hold_first";
inline constexpr std::string_view WrapModeHoldLast = "hold_last";
inline constexpr std::string_view WrapModeBlackout = "blackout";

inline constexpr std::string_view BlendModeLinear = "linear";
inline constexpr std::string_view BlendModeNearest = "nearest";
inline constexpr std::string_view BlendModeStep = "step";
inline constexpr std::string_view BlendModeHoldMidpoint = "hold_midpoint";
inline constexpr std::string_view BlendModeSmoothstep = "smoothstep";
inline constexpr std::string_view BlendModeCubic = "cubic";
inline constexpr std::string_view BlendModeCosine = "cosine";
inline constexpr std::string_view BlendModeGammaLinear = "gamma_linear";
inline constexpr std::string_view BlendModeDitheredLinear = "dithered_linear";

enum class BackgroundMode : uint8_t
{
    Black,
    White,
    PaletteFill,
    PaletteAccent,
};

enum class ColorMode : uint8_t
{
    Palette,
    PaletteAccent,
};

enum class Waveform : uint8_t
{
    Sine,
    Triangle,
    Saw,
    Pulse,
    EasedBreathe,
};

[[nodiscard]] inline uint8_t sanitizeByte(const int32_t value)
{
    return static_cast<uint8_t>(std::clamp(value, int32_t{0}, int32_t{255}));
}

[[nodiscard]] inline uint32_t sanitizeMilliseconds(const int32_t value)
{
    return static_cast<uint32_t>(std::max(value, int32_t{0}));
}

[[nodiscard]] inline float sanitizeUnitInterval(const float value)
{
    return std::clamp(value, 0.0f, 1.0f);
}

[[nodiscard]] inline BackgroundMode parseBackgroundMode(const std::string_view value)
{
    if (value == BackgroundModeBlack)
    {
        return BackgroundMode::Black;
    }

    if (value == BackgroundModeWhite)
    {
        return BackgroundMode::White;
    }

    if (value == BackgroundModePaletteAccent)
    {
        return BackgroundMode::PaletteAccent;
    }

    return BackgroundMode::PaletteFill;
}

[[nodiscard]] inline ColorMode parseColorMode(const std::string_view value)
{
    if (value == ColorModePaletteAccent)
    {
        return ColorMode::PaletteAccent;
    }

    return ColorMode::Palette;
}

[[nodiscard]] inline Waveform parseWaveform(const std::string_view value)
{
    if (value == WaveformTriangle)
    {
        return Waveform::Triangle;
    }

    if (value == WaveformSaw)
    {
        return Waveform::Saw;
    }

    if (value == WaveformPulse)
    {
        return Waveform::Pulse;
    }

    if (value == WaveformEasedBreathe)
    {
        return Waveform::EasedBreathe;
    }

    return Waveform::Sine;
}

[[nodiscard]] inline lw::colors::palettes::WrapMode parseWrapMode(const std::string_view value)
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

[[nodiscard]] inline lw::colors::palettes::BlendMode parseBlendMode(const std::string_view value)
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

template <typename TSettings>
[[nodiscard]] TSettings
applySettingsFromParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters,
                            TSettings settings = {})
{
    for (const auto& [parameterId, value] : parameters)
    {
        if constexpr (requires(TSettings candidate, const uint8_t parsed) { candidate.phaseRate = parsed; })
        {
            if (parameterId == PhaseRateParameterId)
            {
                if (const int32_t* concreteValue = std::get_if<int32_t>(&value))
                {
                    settings.phaseRate = sanitizeByte(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint8_t parsed) { candidate.travelRate = parsed; })
        {
            if (parameterId == TravelRateParameterId)
            {
                if (const int32_t* concreteValue = std::get_if<int32_t>(&value))
                {
                    settings.travelRate = sanitizeByte(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint8_t parsed) { candidate.cycleRate = parsed; })
        {
            if (parameterId == CycleRateParameterId)
            {
                if (const int32_t* concreteValue = std::get_if<int32_t>(&value))
                {
                    settings.cycleRate = sanitizeByte(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint32_t parsed) { candidate.cycleTimeMs = parsed; })
        {
            if (parameterId == CycleTimeMsParameterId)
            {
                if (const int32_t* concreteValue = std::get_if<int32_t>(&value))
                {
                    settings.cycleTimeMs = sanitizeMilliseconds(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const float parsed) { candidate.litFraction = parsed; })
        {
            if (parameterId == LitFractionParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    settings.litFraction = sanitizeUnitInterval(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const float parsed) { candidate.blendAmount = parsed; })
        {
            if (parameterId == BlendAmountParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    settings.blendAmount = sanitizeUnitInterval(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const float parsed) { candidate.edgeSoftness = parsed; })
        {
            if (parameterId == EdgeSoftnessParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    settings.edgeSoftness = sanitizeUnitInterval(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const ColorMode parsed) { candidate.colorMode = parsed; })
        {
            if (parameterId == ColorModeParameterId)
            {
                if (const std::string* concreteValue = std::get_if<std::string>(&value))
                {
                    settings.colorMode = parseColorMode(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const BackgroundMode parsed) { candidate.backgroundMode = parsed; })
        {
            if (parameterId == BackgroundModeParameterId)
            {
                if (const std::string* concreteValue = std::get_if<std::string>(&value))
                {
                    settings.backgroundMode = parseBackgroundMode(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const Waveform parsed) { candidate.waveform = parsed; })
        {
            if (parameterId == WaveformParameterId)
            {
                if (const std::string* concreteValue = std::get_if<std::string>(&value))
                {
                    settings.waveform = parseWaveform(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const lw::colors::palettes::WrapMode parsed) {
                          candidate.wrapMode = parsed;
                      })
        {
            if (parameterId == WrapModeParameterId)
            {
                if (const std::string* concreteValue = std::get_if<std::string>(&value))
                {
                    settings.wrapMode = parseWrapMode(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const lw::colors::palettes::WrapMode parsed) {
                          candidate.samplingOptions.wrapMode = parsed;
                      })
        {
            if (parameterId == WrapModeParameterId)
            {
                if (const std::string* concreteValue = std::get_if<std::string>(&value))
                {
                    settings.samplingOptions.wrapMode = parseWrapMode(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const lw::colors::palettes::BlendMode parsed) {
                          candidate.blendMode = parsed;
                      })
        {
            if (parameterId == BlendModeParameterId)
            {
                if (const std::string* concreteValue = std::get_if<std::string>(&value))
                {
                    settings.blendMode = parseBlendMode(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const lw::colors::palettes::BlendMode parsed) {
                          candidate.samplingOptions.blendMode = parsed;
                      })
        {
            if (parameterId == BlendModeParameterId)
            {
                if (const std::string* concreteValue = std::get_if<std::string>(&value))
                {
                    settings.samplingOptions.blendMode = parseBlendMode(*concreteValue);
                }
            }
        }
    }

    return settings;
}

template <typename TSettings>
[[nodiscard]] TSettings
fillSettingsFromParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters,
                           TSettings settings = {})
{
    return applySettingsFromParameters(parameters, std::move(settings));
}

template <typename TSettings>
[[nodiscard]] lw::colors::palettes::PaletteSampleOptions<Color> samplingOptionsFromSettings(const TSettings& settings)
{
    if constexpr (requires(const TSettings candidate) { candidate.samplingOptions; })
    {
        return settings.samplingOptions;
    }

    return {};
}

template <typename TSampler, typename TSettings>
void writeEffectSamples(PixelView& pixels, RuntimePaletteInterface& palette, uint32_t frameNumber,
                        const TSettings& settings)
{
    const auto options = samplingOptionsFromSettings(settings);
    auto sampler = TSampler(palette, pixels.size(), frameNumber, settings, options);
    auto sampleRange = lw::colors::palettes::PaletteSampleRangeT<Color, TSampler, lw::IndexRange>(
        sampler, lw::IndexRange::fromCount(pixels.size()));
    writeSampleRange(sampleRange, pixels);
}
} // namespace PicoLED::Render::EffectsHelper