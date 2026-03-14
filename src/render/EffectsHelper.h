#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"

namespace PicoLED::Render::EffectsHelper
{

inline constexpr std::string_view PhaseRateParameterId = "phase_rate";
inline constexpr std::string_view TravelRateParameterId = "travel_rate";
inline constexpr std::string_view PhaseTimeMsParameterId = "phase_time_ms";
inline constexpr std::string_view TravelTimeMsParameterId = "travel_time_ms";
inline constexpr std::string_view EdgeSoftnessParameterId = "edge_softness";
inline constexpr std::string_view CycleRateParameterId = "cycle_rate";
inline constexpr std::string_view CycleTimeMsParameterId = "cycle_time_ms";
inline constexpr std::string_view LitFractionParameterId = "lit_fraction";
inline constexpr std::string_view BlendAmountParameterId = "blend_amount";
inline constexpr std::string_view PhaseOffsetFractionParameterId = "phase_offset_fraction";
inline constexpr std::string_view MinimumLevelParameterId = "minimum_level";
inline constexpr std::string_view MaximumLevelParameterId = "maximum_level";
inline constexpr std::string_view BackgroundModeParameterId = "background_mode";
inline constexpr std::string_view WaveformParameterId = "waveform";
inline constexpr std::string_view WrapModeParameterId = "wrap_mode";
inline constexpr std::string_view BlendModeParameterId = "blend_mode";
inline constexpr std::string_view ScalePaletteParameterId = "scale_palette";

inline constexpr std::string_view BackgroundModeBlack = "black";
inline constexpr std::string_view BackgroundModeWhite = "white";
inline constexpr std::string_view BackgroundModeFill = "fill";
inline constexpr std::string_view BackgroundModeFillComplimentary = "fill_complimentary";
inline constexpr std::string_view BackgroundModeBrightest = "brightest";
inline constexpr std::string_view BackgroundModeDarkest = "darkest";
inline constexpr std::string_view BackgroundModeAverage = "average";
inline constexpr std::string_view BackgroundModeBrightestComplimentary = "brightest_complimentary";
inline constexpr std::string_view BackgroundModeDarkestComplimentary = "darkest_complimentary";
inline constexpr std::string_view BackgroundModeAverageComplimentary = "average_complimentary";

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

inline constexpr std::string_view ScalePaletteOff = "off";
inline constexpr std::string_view ScalePaletteOn = "on";

enum class BackgroundMode : uint8_t
{
    Black,
    White,
    Fill,
    FillComplimentary,
    Brightest,
    Darkest,
    Average,
    BrightestComplimentary,
    DarkestComplimentary,
    AverageComplimentary,
};

enum class Waveform : uint8_t
{
    Sine,
    Triangle,
    Saw,
    Pulse,
    EasedBreathe,
};

class BackgroundColorSampler
{
  public:
    BackgroundColorSampler(const lw::colors::palettes::IPalette<Color>& palette, const BackgroundMode backgroundMode,
                           lw::colors::palettes::PaletteSampleOptions<Color> options, const size_t accentPaletteIndex,
                           const size_t paletteFillOffset = 0)
        : palette_(palette), backgroundMode_(backgroundMode), backgroundColor_{}, options_(options),
          accentPaletteIndex_(accentPaletteIndex), paletteFillOffset_(paletteFillOffset)
    {
        if (backgroundMode_ != BackgroundMode::Fill && backgroundMode_ != BackgroundMode::FillComplimentary)
        {
            backgroundColor_ = computeFixedBackgroundColor();
        }
    }

    [[nodiscard]] Color operator()(const size_t paletteIndex) const
    {
        if (backgroundMode_ == BackgroundMode::Black)
        {
            return {};
        }

        if (backgroundMode_ == BackgroundMode::Fill)
        {
            return sampleFillColor(paletteIndex);
        }

        if (backgroundMode_ == BackgroundMode::FillComplimentary)
        {
            return invertColor(sampleFillColor(paletteIndex));
        }

        if (backgroundMode_ != BackgroundMode::Black)
        {
            return backgroundColor_;
        }

        return {};
    }

  private:
    [[nodiscard]] Color computeFixedBackgroundColor() const
    {
        switch (backgroundMode_)
        {
            case BackgroundMode::White:
                return Color{Color::MaxComponent, Color::MaxComponent, Color::MaxComponent, 0, 0};

            case BackgroundMode::Brightest:
                return computeExtremeStopColor(true);

            case BackgroundMode::Darkest:
                return computeExtremeStopColor(false);

            case BackgroundMode::Average:
                return computeAverageStopColor();

            case BackgroundMode::BrightestComplimentary:
                return invertColor(computeExtremeStopColor(true));

            case BackgroundMode::DarkestComplimentary:
                return invertColor(computeExtremeStopColor(false));

            case BackgroundMode::AverageComplimentary:
                return invertColor(computeAverageStopColor());

            case BackgroundMode::Black:
            case BackgroundMode::Fill:
            case BackgroundMode::FillComplimentary:
            default:
                return {};
        }
    }

    [[nodiscard]] Color sampleFillColor(const size_t paletteIndex) const
    {
        return lw::colors::palettes::samplePaletteAt<Color>(palette_.stops(), paletteFillOffset_ + paletteIndex,
                                                            options_);
    }

    [[nodiscard]] Color computeExtremeStopColor(const bool preferBrightest) const
    {
        const auto stops = palette_.stops();
        if (stops.empty())
        {
            return {};
        }

        Color selected = stops.front().color;
        for (const auto& stop : stops)
        {
            if (preferBrightest)
            {
                if (stop.color > selected)
                {
                    selected = stop.color;
                }
            }
            else if (stop.color < selected)
            {
                selected = stop.color;
            }
        }

        return selected;
    }

    [[nodiscard]] Color computeAverageStopColor() const
    {
        const auto stops = palette_.stops();
        if (stops.empty())
        {
            return {};
        }

        uint64_t red = 0;
        uint64_t green = 0;
        uint64_t blue = 0;
        uint64_t coolWhite = 0;
        uint64_t warmWhite = 0;

        for (const auto& stop : stops)
        {
            red += static_cast<uint64_t>(stop.color['R']);
            green += static_cast<uint64_t>(stop.color['G']);
            blue += static_cast<uint64_t>(stop.color['B']);
            coolWhite += static_cast<uint64_t>(stop.color['C']);
            warmWhite += static_cast<uint64_t>(stop.color['W']);
        }

        const uint64_t count = static_cast<uint64_t>(stops.size());
        return Color{static_cast<Color::ComponentType>(red / count), static_cast<Color::ComponentType>(green / count),
                     static_cast<Color::ComponentType>(blue / count),
                     static_cast<Color::ComponentType>(coolWhite / count),
                     static_cast<Color::ComponentType>(warmWhite / count)};
    }

    [[nodiscard]] static Color invertColor(const Color& color)
    {
        return Color{static_cast<Color::ComponentType>(Color::MaxComponent - color['R']),
                     static_cast<Color::ComponentType>(Color::MaxComponent - color['G']),
                     static_cast<Color::ComponentType>(Color::MaxComponent - color['B']),
                     static_cast<Color::ComponentType>(Color::MaxComponent - color['C']),
                     static_cast<Color::ComponentType>(Color::MaxComponent - color['W'])};
    }

    const lw::colors::palettes::IPalette<Color>& palette_;
    BackgroundMode backgroundMode_ = BackgroundMode::Black;
    Color backgroundColor_{};
    lw::colors::palettes::PaletteSampleOptions<Color> options_{};
    size_t accentPaletteIndex_ = 0;
    size_t paletteFillOffset_ = 0;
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

[[nodiscard]] inline uint16_t sanitizeUnitIntervalU16(const float value)
{
    const float clamped = sanitizeUnitInterval(value);
    return static_cast<uint16_t>(clamped * 65535.0f);
}

[[nodiscard]] inline uint16_t scaleUnitU16(const uint16_t value, const uint16_t factor)
{
    return static_cast<uint16_t>((static_cast<uint32_t>(value) * static_cast<uint32_t>(factor) + 32767U) / 65535U);
}

[[nodiscard]] inline uint16_t interpolateUnitU16(const uint16_t start, const uint16_t end, const uint16_t factor)
{
    if (start == end)
    {
        return start;
    }

    if (start < end)
    {
        return static_cast<uint16_t>(start + scaleUnitU16(static_cast<uint16_t>(end - start), factor));
    }

    return static_cast<uint16_t>(start - scaleUnitU16(static_cast<uint16_t>(start - end), factor));
}

[[nodiscard]] inline uint16_t scaleRatioToU16(const uint32_t numerator, const uint32_t denominator)
{
    if (denominator == 0 || numerator == 0)
    {
        return 0;
    }

    uint32_t remainder = numerator % denominator;
    uint16_t scaled = 0;

    for (uint8_t bit = 0; bit < 16; ++bit)
    {
        scaled = static_cast<uint16_t>(scaled << 1U);

        const uint32_t gap = denominator - remainder;
        if (remainder >= gap)
        {
            remainder -= gap;
            scaled = static_cast<uint16_t>(scaled | 0x0001U);
        }
        else
        {
            remainder += remainder;
        }
    }

    return scaled;
}

[[nodiscard]] inline uint16_t computeCyclePhaseU16(const uint32_t frameNumber, const uint32_t cycleTimeMs)
{
    if (cycleTimeMs == 0)
    {
        return 0;
    }

    const uint32_t remainder = frameNumber % cycleTimeMs;
    return scaleRatioToU16(remainder, cycleTimeMs);
}

struct TravelBlendState
{
    float seamPosition = 1.0f;
};

[[nodiscard]] inline float computeNormalizedCyclePosition(const uint32_t frameNumber, const uint32_t cycleTimeMs)
{
    if (cycleTimeMs == 0)
    {
        return 0.0f;
    }

    return static_cast<float>(frameNumber % cycleTimeMs) / static_cast<float>(cycleTimeMs);
}

[[nodiscard]] inline size_t computePalettePhaseIndex(const uint32_t frameNumber, const uint32_t phaseTimeMs,
                                                     const float phaseOffsetFraction = 0.0f)
{
    const uint16_t phaseOffset = sanitizeUnitIntervalU16(phaseOffsetFraction);
    const uint16_t animatedPhase = phaseTimeMs == 0 ? 0U : computeCyclePhaseU16(frameNumber, phaseTimeMs);
    return static_cast<size_t>(static_cast<uint16_t>(animatedPhase + phaseOffset) >> 8U);
}

[[nodiscard]] inline TravelBlendState computeTravelBlendState(const uint32_t frameNumber, const uint32_t travelTimeMs,
                                                              const bool bounceRefill)
{
    if (travelTimeMs == 0)
    {
        return TravelBlendState{};
    }

    if (!bounceRefill)
    {
        return TravelBlendState{computeNormalizedCyclePosition(frameNumber, travelTimeMs)};
    }

    const uint32_t cycleLengthMs = travelTimeMs * 2U;
    const uint32_t cyclePhaseMs = cycleLengthMs == 0 ? 0U : frameNumber % cycleLengthMs;

    if (cyclePhaseMs <= travelTimeMs)
    {
        return TravelBlendState{static_cast<float>(cyclePhaseMs) / static_cast<float>(travelTimeMs)};
    }

    const uint32_t reversePhaseMs = cyclePhaseMs - travelTimeMs;
    return TravelBlendState{1.0f - (static_cast<float>(reversePhaseMs) / static_cast<float>(travelTimeMs))};
}

[[nodiscard]] inline uint16_t sampleEnvelopeLut(const std::array<uint16_t, 257>& lut, const uint16_t phase)
{
    const uint16_t segmentIndex = static_cast<uint16_t>(phase >> 8);
    const uint16_t fraction = static_cast<uint16_t>(static_cast<uint32_t>(phase & 0xFFU) * 257U);
    return interpolateUnitU16(lut[segmentIndex], lut[segmentIndex + 1U], fraction);
}

[[nodiscard]] inline const std::array<uint16_t, 257>& sineEnvelopeLut()
{
    static const std::array<uint16_t, 257> lut = []()
    {
        std::array<uint16_t, 257> values{};
        for (size_t index = 0; index < values.size(); ++index)
        {
            const float normalizedPhase = static_cast<float>(index) / 256.0f;
            values[index] =
                sanitizeUnitIntervalU16(0.5f * (1.0f + std::cos(normalizedPhase * 2.0f * std::numbers::pi_v<float>)));
        }

        return values;
    }();

    return lut;
}

[[nodiscard]] inline const std::array<uint16_t, 257>& easedBreatheEnvelopeLut()
{
    static const std::array<uint16_t, 257> lut = []()
    {
        std::array<uint16_t, 257> values{};
        for (size_t index = 0; index < values.size(); ++index)
        {
            const float normalizedPhase = static_cast<float>(index) / 256.0f;
            const float triangle = 2.0f * std::abs(normalizedPhase - 0.5f);
            values[index] = sanitizeUnitIntervalU16(triangle * triangle * triangle *
                                                    (triangle * ((triangle * 6.0f) - 15.0f) + 10.0f));
        }

        return values;
    }();

    return lut;
}

[[nodiscard]] inline float computeWaveformEnvelope(const float cyclePhase, const Waveform waveform)
{
    const float normalizedPhase = cyclePhase - std::floor(cyclePhase);

    switch (waveform)
    {
        case Waveform::Triangle:
            return 2.0f * std::abs(normalizedPhase - 0.5f);

        case Waveform::Saw:
            return 1.0f - normalizedPhase;

        case Waveform::Pulse:
            return normalizedPhase < 0.5f ? 1.0f : 0.0f;

        case Waveform::EasedBreathe:
        {
            const float triangle = 2.0f * std::abs(normalizedPhase - 0.5f);
            return triangle * triangle * triangle * (triangle * ((triangle * 6.0f) - 15.0f) + 10.0f);
        }

        case Waveform::Sine:
        default:
            return 0.5f * (1.0f + std::cos(normalizedPhase * 2.0f * std::numbers::pi_v<float>));
    }
}

[[nodiscard]] inline uint16_t computeWaveformEnvelopeU16(const uint16_t phase, const Waveform waveform)
{
    switch (waveform)
    {
        case Waveform::Triangle:
        {
            const uint32_t distance =
                phase > 32768U ? static_cast<uint32_t>(phase - 32768U) : static_cast<uint32_t>(32768U - phase);
            return static_cast<uint16_t>(std::min<uint32_t>(65535U, distance * 2U));
        }

        case Waveform::Saw:
            return static_cast<uint16_t>(65535U - phase);

        case Waveform::Pulse:
            return phase < 32768U ? 65535U : 0U;

        case Waveform::EasedBreathe:
            return sampleEnvelopeLut(easedBreatheEnvelopeLut(), phase);

        case Waveform::Sine:
        default:
            return sampleEnvelopeLut(sineEnvelopeLut(), phase);
    }
}

[[nodiscard]] inline uint16_t computeWaveformLevel(const uint32_t frameNumber, const uint32_t cycleTimeMs,
                                                   const Waveform waveform, const float minimumLevel,
                                                   const float maximumLevel, const float phaseOffsetFraction = 0.0f)
{
    const uint16_t lowerLevel = sanitizeUnitIntervalU16(std::min(minimumLevel, maximumLevel));
    const uint16_t upperLevel = sanitizeUnitIntervalU16(std::max(minimumLevel, maximumLevel));

    if (cycleTimeMs == 0)
    {
        return upperLevel;
    }

    const uint16_t cyclePhase = computeCyclePhaseU16(frameNumber, cycleTimeMs);
    const uint16_t phaseOffset = sanitizeUnitIntervalU16(phaseOffsetFraction);
    const uint16_t shiftedPhase = static_cast<uint16_t>(cyclePhase + phaseOffset);
    const uint16_t envelope = computeWaveformEnvelopeU16(shiftedPhase, waveform);
    return interpolateUnitU16(lowerLevel, upperLevel, envelope);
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

    if (value == BackgroundModeFillComplimentary)
    {
        return BackgroundMode::FillComplimentary;
    }

    if (value == BackgroundModeBrightest)
    {
        return BackgroundMode::Brightest;
    }

    if (value == BackgroundModeDarkest)
    {
        return BackgroundMode::Darkest;
    }

    if (value == BackgroundModeAverage)
    {
        return BackgroundMode::Average;
    }

    if (value == BackgroundModeBrightestComplimentary)
    {
        return BackgroundMode::BrightestComplimentary;
    }

    if (value == BackgroundModeDarkestComplimentary)
    {
        return BackgroundMode::DarkestComplimentary;
    }

    if (value == BackgroundModeAverageComplimentary)
    {
        return BackgroundMode::AverageComplimentary;
    }

    return BackgroundMode::Fill;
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

[[nodiscard]] inline bool parseScalePalette(const std::string_view value)
{
    return value == ScalePaletteOn;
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

        if constexpr (requires(TSettings candidate, const uint32_t parsed) { candidate.phaseTimeMs = parsed; })
        {
            if (parameterId == PhaseTimeMsParameterId)
            {
                if (const int32_t* concreteValue = std::get_if<int32_t>(&value))
                {
                    settings.phaseTimeMs = sanitizeMilliseconds(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint32_t parsed) { candidate.travelTimeMs = parsed; })
        {
            if (parameterId == TravelTimeMsParameterId)
            {
                if (const int32_t* concreteValue = std::get_if<int32_t>(&value))
                {
                    settings.travelTimeMs = sanitizeMilliseconds(*concreteValue);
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

        if constexpr (requires(TSettings candidate, const float parsed) { candidate.phaseOffsetFraction = parsed; })
        {
            if (parameterId == PhaseOffsetFractionParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    settings.phaseOffsetFraction = sanitizeUnitInterval(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const float parsed) { candidate.minimumLevel = parsed; })
        {
            if (parameterId == MinimumLevelParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    settings.minimumLevel = sanitizeUnitInterval(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const float parsed) { candidate.maximumLevel = parsed; })
        {
            if (parameterId == MaximumLevelParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    settings.maximumLevel = sanitizeUnitInterval(*concreteValue);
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

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const bool parsed) { candidate.scalePalette = parsed; })
        {
            if (parameterId == ScalePaletteParameterId)
            {
                if (const bool* concreteValue = std::get_if<bool>(&value))
                {
                    settings.scalePalette = *concreteValue;
                }
                else if (const std::string* concreteValue = std::get_if<std::string>(&value))
                {
                    settings.scalePalette = parseScalePalette(*concreteValue);
                }

                continue;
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

template <typename TSettings>
[[nodiscard]] lw::colors::palettes::PaletteSampleOptions<Color> samplingOptionsForRender(const TSettings& settings,
                                                                                         const size_t pixelCount)
{
    auto options = samplingOptionsFromSettings(settings);

    if constexpr (requires(const TSettings candidate) { candidate.scalePalette; })
    {
        options.scaledSampleCount = settings.scalePalette ? pixelCount : 0U;
    }

    return options;
}

template <typename TSampler, typename TSettings>
void writeEffectSamples(PixelView& pixels, RuntimePaletteInterface& palette, uint32_t frameNumber,
                        const TSettings& settings)
{
    const auto options = samplingOptionsForRender(settings, pixels.size());
    auto sampler = TSampler(palette, pixels.size(), frameNumber, settings, options);
    auto sampleRange = lw::colors::palettes::PaletteSampleRangeT<Color, TSampler, lw::IndexRange>(
        sampler, lw::IndexRange::fromCount(pixels.size()));
    writeSampleRange(sampleRange, pixels);
}
} // namespace PicoLED::Render::EffectsHelper