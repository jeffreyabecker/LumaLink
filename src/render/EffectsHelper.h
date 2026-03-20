#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <utility>

#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/RuntimePaletteTypes.h"

namespace PicoLED::Render::EffectsHelper
{

inline constexpr std::string_view ScrollRateParameterId = "scroll_rate";
inline constexpr std::string_view DriftRateParameterId = "drift_rate";
inline constexpr std::string_view TravelRateParameterId = "travel_rate";
inline constexpr std::string_view EdgeSoftnessParameterId = "edge_softness";
inline constexpr std::string_view CycleRateParameterId = "cycle_rate";
inline constexpr std::string_view PhaseOffsetFractionParameterId = "phase_offset_fraction";
inline constexpr std::string_view ChurnRateParameterId = "churn_rate";
inline constexpr std::string_view DensityParameterId = "density";
inline constexpr std::string_view FlickerDepthParameterId = "flicker_depth";
inline constexpr std::string_view BackgroundLevelParameterId = "background_level";
inline constexpr std::string_view BlendAmountParameterId = "blend_amount";
inline constexpr std::string_view RgbOnlyParameterId = "rgb_only";
inline constexpr std::string_view MinimumLevelParameterId = "minimum_level";
inline constexpr std::string_view MaximumLevelParameterId = "maximum_level";
inline constexpr std::string_view PhaseSkewParameterId = "phase_skew";
inline constexpr std::string_view TravelModeParameterId = "travel_mode";
inline constexpr std::string_view BackgroundModeParameterId = "background_mode";
inline constexpr std::string_view WaveformParameterId = "waveform";
inline constexpr std::string_view WrapModeParameterId = "wrap_mode";
inline constexpr std::string_view BlendModeParameterId = "blend_mode";
inline constexpr std::string_view ScalePaletteParameterId = "scale_palette";
inline constexpr std::string_view PaletteStepParameterId = "palette_step";
inline constexpr uint32_t DefaultPaletteStep = 1U;

// Fixed-point rate representation used by all shared timing helpers.
// Rate parameters are stored and consumed as Q5 values: 5 fractional bits, uint32_t container.
// rateToQ5(N) maps a whole-number rate N to Q5; floatToRateQ5(f) maps a fractional rate.
// Sub-1 rates: Q5=16 = rate 0.5 (phase advance every 2 ticks), Q5=1 = rate 1/32.
// Maximum representable whole-number rate: 10000 → Q5 = 320000 (fits in uint32_t).
inline constexpr uint32_t RateQ5FractionalBits = 5U;
inline constexpr uint32_t RateQ5Scale = 1U << RateQ5FractionalBits;

[[nodiscard]] inline constexpr uint32_t rateToQ5(const uint32_t integerRate)
{
    return integerRate * RateQ5Scale;
}

[[nodiscard]] inline uint32_t floatToRateQ5(const float floatRate)
{
    if (floatRate <= 0.0f)
    {
        return 0U;
    }
    return static_cast<uint32_t>(floatRate * static_cast<float>(RateQ5Scale) + 0.5f);
}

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

inline constexpr std::string_view TravelModeOneWayReset = "one_way_reset";
inline constexpr std::string_view TravelModeBounceRefill = "bounce_refill";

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

enum class TravelMode : uint8_t
{
    OneWayReset,
    BounceRefill,
};

class PixelViewSampler
{
  public:
    PixelViewSampler(PixelView& pixels) : pixels_(pixels) {}

    [[nodiscard]] Color operator()(const size_t index) const { return pixels_[index]; }

  private:
    PixelView& pixels_;
};
class BackgroundColorSampler
{
  public:
    BackgroundColorSampler(const lw::colors::palettes::IPalette<Color>& palette, const BackgroundMode backgroundMode,
                           lw::colors::palettes::PaletteSampleOptions<Color> options,
                           const size_t paletteFillOffset = 0)
        : palette_(palette), backgroundMode_(backgroundMode), backgroundColor_{}, options_(options),
          paletteFillOffset_(paletteFillOffset)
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
    size_t paletteFillOffset_ = 0;
};

[[nodiscard]] inline uint32_t sanitizeTickCount(const int32_t value)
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
    return static_cast<uint16_t>((clamped * 65535.0f) + 0.5f);
}

[[nodiscard]] inline uint16_t sanitizeWaveformFractionU16(const float value)
{
    // WaveformEngine fractional settings use the same closed 16-bit unit domain
    // as the runtime sampler and envelope math.
    return sanitizeUnitIntervalU16(value);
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

[[nodiscard]] inline uint16_t smoothstepUnitU16(const uint16_t progress)
{
    if (progress == 0U || progress == 65535U)
    {
        return progress;
    }

    static constexpr uint64_t UnitIntervalMaxU64 = 65535ULL;
    const uint64_t value = static_cast<uint64_t>(progress);
    const uint64_t numerator = (3ULL * value * value * UnitIntervalMaxU64) - (2ULL * value * value * value);
    const uint64_t denominator = UnitIntervalMaxU64 * UnitIntervalMaxU64;
    return static_cast<uint16_t>((numerator + (denominator / 2ULL)) / denominator);
}

[[nodiscard]] inline uint16_t scaleRatioToU16(const uint32_t numerator, const uint32_t denominator)
{
    if (denominator == 0 || numerator == 0)
    {
        return 0;
    }

    const uint32_t remainder = numerator % denominator;
    const uint64_t scaled = (static_cast<uint64_t>(remainder) * 65535ULL) + static_cast<uint64_t>(denominator / 2U);
    return static_cast<uint16_t>(scaled / static_cast<uint64_t>(denominator));
}

[[nodiscard]] inline uint16_t scaleClosedRatioToU16(const uint32_t numerator, const uint32_t denominator)
{
    if (denominator == 0U || numerator == 0U)
    {
        return 0U;
    }

    if (numerator >= denominator)
    {
        return 65535U;
    }

    const uint64_t scaled = (static_cast<uint64_t>(numerator) * 65535ULL) + static_cast<uint64_t>(denominator / 2U);
    return static_cast<uint16_t>(scaled / static_cast<uint64_t>(denominator));
}

// All _rate parameters are stored as Q5 fixed-point (see RateQ5FractionalBits).
// rateToQ5(218) ≈ 10-second cycle at 30 FPS; rateToQ5(2185) ≈ 1-second cycle at 30 FPS.
// Sub-1 rates: Q5=16 (rate 0.5) produces a visible phase change every 2 ticks.
// Uses uint64_t intermediate to avoid overflow before the right-shift.
[[nodiscard]] inline uint32_t computeRateIncrement(const uint32_t tickDelta, const uint32_t rateQ5)
{
    return static_cast<uint32_t>((static_cast<uint64_t>(tickDelta) * rateQ5) >> RateQ5FractionalBits);
}

// Returns the U16 phase position at the current tick using a Q5 rate.
// rateQ5 = 0 returns 0 (frozen). Higher rateQ5 = faster animation.
[[nodiscard]] inline uint16_t computeTickCyclePhaseU16(const EffectTimingContext& timingContext, const uint32_t rateQ5)
{
    return static_cast<uint16_t>(computeRateIncrement(timingContext.tickIndex, rateQ5));
}

struct TravelBlendState
{
    uint16_t seamPosition = 65535U;
};

// Returns the palette domain index [0, PaletteDomainMaxIndex] at the current tick.
// rateQ5 = 0 returns phaseOffset only (frozen). Higher rateQ5 = faster palette scroll.
[[nodiscard]] inline size_t computeTickPalettePhaseIndex(const EffectTimingContext& timingContext,
                                                         const uint32_t rateQ5, const uint16_t phaseOffsetFraction)
{
    static constexpr size_t PaletteDomainSize = static_cast<size_t>(PicoLED::PaletteDomainMaxIndex) + 1U;
    const size_t phaseOffset =
        (static_cast<uint64_t>(phaseOffsetFraction) * static_cast<uint64_t>(PaletteDomainSize - 1U) + 32767ULL) /
        65535ULL;

    const uint16_t phaseU16 = static_cast<uint16_t>(computeRateIncrement(timingContext.tickIndex, rateQ5));
    const size_t animatedPhase =
        static_cast<size_t>(static_cast<uint64_t>(phaseU16) * static_cast<uint64_t>(PaletteDomainSize) / 65536ULL);
    return (phaseOffset + animatedPhase) % PaletteDomainSize;
}

[[nodiscard]] inline size_t computeTickPalettePhaseIndex(const EffectTimingContext& timingContext,
                                                         const uint32_t rateQ5, const float phaseOffsetFraction = 0.0f)
{
    return computeTickPalettePhaseIndex(timingContext, rateQ5, sanitizeUnitIntervalU16(phaseOffsetFraction));
}

// Returns the seam blend state for travelling effects at the current tick.
// rateQ5 = 0 returns the default state (seam past all pixels; full foreground visible).
// bounceRefill = false: forward sweep; bounceRefill = true: forward then backward bounce.
[[nodiscard]] inline TravelBlendState computeTickTravelBlendState(const EffectTimingContext& timingContext,
                                                                  const uint32_t rateQ5, const bool bounceRefill)
{
    if (rateQ5 == 0U)
    {
        return TravelBlendState{};
    }

    if (!bounceRefill)
    {
        return TravelBlendState{computeTickCyclePhaseU16(timingContext, rateQ5)};
    }

    // Bounce: first half of U16 domain is forward sweep, second half is backward sweep.
    const uint16_t fullPhase = computeTickCyclePhaseU16(timingContext, rateQ5);
    const uint16_t halfPhase = fullPhase <= 32767U ? fullPhase : static_cast<uint16_t>(65535U - fullPhase);
    return TravelBlendState{scaleClosedRatioToU16(halfPhase, 32767U)};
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

[[nodiscard]] inline TravelMode parseTravelMode(const std::string_view value)
{
    return value == TravelModeBounceRefill ? TravelMode::BounceRefill : TravelMode::OneWayReset;
}

[[nodiscard]] inline uint32_t sanitizePaletteStep(const int32_t value)
{
    static constexpr int32_t MaxPaletteStep = static_cast<int32_t>(
        static_cast<size_t>(PicoLED::PaletteDomainMaxIndex) > static_cast<size_t>(std::numeric_limits<int32_t>::max())
            ? std::numeric_limits<int32_t>::max()
            : static_cast<int32_t>(PicoLED::PaletteDomainMaxIndex));
    return static_cast<uint32_t>(std::clamp<int32_t>(value, 0, MaxPaletteStep));
}

template <typename TSettings>
[[nodiscard]] TSettings
applySettingsFromParameters(const std::span<std::pair<std::string_view, EffectParameterValue>>& parameters,
                            TSettings settings = {})
{
    for (const auto& [parameterId, value] : parameters)
    {
        if constexpr (requires(TSettings candidate, const uint32_t parsed) { candidate.scrollRate = parsed; })
        {
            if (parameterId == ScrollRateParameterId)
            {
                if (const int32_t* iv = std::get_if<int32_t>(&value))
                {
                    settings.scrollRate = rateToQ5(sanitizeTickCount(*iv));
                }
                else if (const float* fv = std::get_if<float>(&value))
                {
                    settings.scrollRate = floatToRateQ5(*fv);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint32_t parsed) { candidate.driftRate = parsed; })
        {
            if (parameterId == DriftRateParameterId)
            {
                if (const int32_t* iv = std::get_if<int32_t>(&value))
                {
                    settings.driftRate = rateToQ5(sanitizeTickCount(*iv));
                }
                else if (const float* fv = std::get_if<float>(&value))
                {
                    settings.driftRate = floatToRateQ5(*fv);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint32_t parsed) { candidate.travelRate = parsed; })
        {
            if (parameterId == TravelRateParameterId)
            {
                if (const int32_t* iv = std::get_if<int32_t>(&value))
                {
                    settings.travelRate = rateToQ5(sanitizeTickCount(*iv));
                }
                else if (const float* fv = std::get_if<float>(&value))
                {
                    settings.travelRate = floatToRateQ5(*fv);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint32_t parsed) { candidate.cycleRate = parsed; })
        {
            if (parameterId == CycleRateParameterId)
            {
                if (const int32_t* iv = std::get_if<int32_t>(&value))
                {
                    settings.cycleRate = rateToQ5(sanitizeTickCount(*iv));
                }
                else if (const float* fv = std::get_if<float>(&value))
                {
                    settings.cycleRate = floatToRateQ5(*fv);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint16_t parsed) { candidate.phaseOffsetFraction = parsed; })
        {
            if (parameterId == PhaseOffsetFractionParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    if constexpr (requires(TSettings candidate) { candidate.waveform; })
                    {
                        settings.phaseOffsetFraction = sanitizeWaveformFractionU16(*concreteValue);
                    }
                    else
                    {
                        settings.phaseOffsetFraction = sanitizeUnitIntervalU16(*concreteValue);
                    }
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint32_t parsed) { candidate.churnRate = parsed; })
        {
            if (parameterId == ChurnRateParameterId)
            {
                if (const int32_t* iv = std::get_if<int32_t>(&value))
                {
                    settings.churnRate = rateToQ5(sanitizeTickCount(*iv));
                }
                else if (const float* fv = std::get_if<float>(&value))
                {
                    settings.churnRate = floatToRateQ5(*fv);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint16_t parsed) { candidate.density = parsed; })
        {
            if (parameterId == DensityParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    settings.density = sanitizeUnitIntervalU16(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint16_t parsed) { candidate.flickerDepth = parsed; })
        {
            if (parameterId == FlickerDepthParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    settings.flickerDepth = sanitizeUnitIntervalU16(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint16_t parsed) { candidate.backgroundLevel = parsed; })
        {
            if (parameterId == BackgroundLevelParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    settings.backgroundLevel = sanitizeUnitIntervalU16(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint16_t parsed) { candidate.blendAmount = parsed; })
        {
            if (parameterId == BlendAmountParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    settings.blendAmount = sanitizeUnitIntervalU16(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const bool parsed) { candidate.rgbOnly = parsed; })
        {
            if (parameterId == RgbOnlyParameterId)
            {
                if (const bool* concreteValue = std::get_if<bool>(&value))
                {
                    settings.rgbOnly = *concreteValue;
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint16_t parsed) { candidate.minimumLevel = parsed; })
        {
            if (parameterId == MinimumLevelParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    settings.minimumLevel = sanitizeWaveformFractionU16(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint16_t parsed) { candidate.maximumLevel = parsed; })
        {
            if (parameterId == MaximumLevelParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    settings.maximumLevel = sanitizeWaveformFractionU16(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint16_t parsed) { candidate.phaseSkew = parsed; })
        {
            if (parameterId == PhaseSkewParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    settings.phaseSkew = sanitizeWaveformFractionU16(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint16_t parsed) { candidate.edgeSoftness = parsed; })
        {
            if (parameterId == EdgeSoftnessParameterId)
            {
                if (const float* concreteValue = std::get_if<float>(&value))
                {
                    settings.edgeSoftness = sanitizeUnitIntervalU16(*concreteValue);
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

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const uint32_t parsed) { candidate.paletteStep = parsed; })
        {
            if (parameterId == PaletteStepParameterId)
            {
                if (const int32_t* concreteValue = std::get_if<int32_t>(&value))
                {
                    settings.paletteStep = sanitizePaletteStep(*concreteValue);
                }

                continue;
            }
        }

        if constexpr (requires(TSettings candidate, const TravelMode parsed) { candidate.travelMode = parsed; })
        {
            if (parameterId == TravelModeParameterId)
            {
                if (const std::string* concreteValue = std::get_if<std::string>(&value))
                {
                    settings.travelMode = parseTravelMode(*concreteValue);
                }

                continue;
            }
        }
    }

    return settings;
}

template <typename TSettings> void updatePalette(RuntimePaletteInterface& palette, const TSettings& settings)
{
    if constexpr (requires(const TSettings candidate) { candidate.paletteStep; })
    {
        palette.update(settings.paletteStep);
    }
    else
    {
        palette.update(DefaultPaletteStep);
    }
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
void writeEffectSamples(PixelView& pixels, RuntimePaletteInterface& palette, const EffectTimingContext& timingContext,
                        const TSettings& settings)
{
    const auto options = samplingOptionsForRender(settings, pixels.size());
    auto sampler = TSampler(palette, pixels.size(), timingContext, settings, options);
    (void)lw::colors::palettes::writeSampleRange(sampler, pixels);
}

// Density divisor used by computeRateBasedScheduleHint. Yields roughly 2-second
// skip windows at the default rateToQ5(218) rate ((218 >> 5) / 32 = 6 ticks).
inline constexpr uint32_t DefaultScheduleHintDensity = 32U;

// Converts a Q5 rate to a cadence-tick schedule hint.
// rateQ5 = 0: returns 1 (frozen effect; render every tick for liveness).
// rateQ5 < RateQ5Scale (sub-1 rate): returns RateQ5Scale / rateQ5 — the tick distance
//   between visible phase advances (e.g. Q5=16 → hint=2, phase changes every 2 ticks).
// rateQ5 >= RateQ5Scale (integer rate): returns max(1, (rateQ5 >> bits) / densityDivisor),
//   which is the same coarse density window as the pre-Q5 formula.
[[nodiscard]] inline uint32_t computeRateBasedScheduleHint(const uint32_t rateQ5,
                                                           const uint32_t densityDivisor = DefaultScheduleHintDensity)
{
    if (rateQ5 == 0U)
    {
        return 1U;
    }

    if (rateQ5 < RateQ5Scale)
    {
        // Sub-1 rate: one visible phase change occurs every (RateQ5Scale / rateQ5) ticks.
        return RateQ5Scale / rateQ5;
    }

    return std::max(uint32_t{1U}, (rateQ5 >> RateQ5FractionalBits) / densityDivisor);
}

} // namespace PicoLED::Render::EffectsHelper