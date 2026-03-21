#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include "render/EffectParameters.h"
#include "render/PaletteDomainCompat.h"
#include "render/effects/Waveform.h"
#include "colors/palette/Sampling.h"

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

[[nodiscard]] inline lw::colors::palettes::PaletteSampleOptions<Color> makeDefaultSampleOptions()
{
    lw::colors::palettes::PaletteSampleOptions<Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    return options;
}

[[nodiscard]] inline std::tuple<bool, rendering_rate_t> readRateValue(const EffectParameterValue& value,
                                                                      EffectRenderingContext& context)
{
    (void)context;

    if (const int32_t* concreteValue = std::get_if<int32_t>(&value))
    {
        return {true, rateFromWholeUnits(*concreteValue)};
    }

    if (const float* concreteValue = std::get_if<float>(&value))
    {
        return {true, rateFromFloatUnits(*concreteValue)};
    }

    return {false, rendering_rate_t::zero()};
}

[[nodiscard]] inline rendering_rate_t rateFromCycleDurationSeconds(const float seconds,
                                                                   const EffectRenderingContext& context = {})
{
    if (!(seconds > 0.0f))
    {
        return rendering_rate_t::zero();
    }

    const uint32_t millisecondsPerTick = std::max<uint32_t>(1U, context.millisecondsPerTick);
    const float ticksPerSecond = 1000.0f / static_cast<float>(millisecondsPerTick);
    const float rate = 65536.0f / (seconds * ticksPerSecond);
    return rateFromFloatUnits(rate);
}

// Parse a user-facing cycle duration (seconds per cycle) into the internal fixed-point rate.
// Accepts either `int32_t` (interpreted as seconds) or `float` seconds.
[[nodiscard]] inline std::tuple<bool, rendering_rate_t> readCycleDurationValue(const EffectParameterValue& value,
                                                                               EffectRenderingContext& context)
{
    float seconds = 0.0f;

    if (const int32_t* concreteInt = std::get_if<int32_t>(&value))
    {
        seconds = static_cast<float>(*concreteInt);
    }
    else if (const float* concreteFloat = std::get_if<float>(&value))
    {
        seconds = *concreteFloat;
    }
    else
    {
        return {false, rendering_rate_t::zero()};
    }

    return {true, rateFromCycleDurationSeconds(seconds, context)};
}

[[nodiscard]] inline std::tuple<bool, uint16_t> readUnitIntervalValue(const EffectParameterValue& value,
                                                                      EffectRenderingContext& context)
{
    (void)context;

    if (const float* concreteValue = std::get_if<float>(&value))
    {
        return {true, sanitizeUnitIntervalU16(*concreteValue)};
    }

    return {false, 0U};
}

[[nodiscard]] inline std::tuple<bool, uint16_t> readWaveformFractionValue(const EffectParameterValue& value,
                                                                          EffectRenderingContext& context)
{
    (void)context;

    if (const float* concreteValue = std::get_if<float>(&value))
    {
        return {true, sanitizeUnitIntervalU16(std::clamp(*concreteValue, 0.0f, 1.0f))};
    }

    return {false, 0U};
}

[[nodiscard]] inline std::tuple<bool, bool> readBoolValue(const EffectParameterValue& value,
                                                          EffectRenderingContext& context)
{
    (void)context;

    if (const bool* concreteValue = std::get_if<bool>(&value))
    {
        return {true, *concreteValue};
    }

    return {false, false};
}

[[nodiscard]] inline std::tuple<bool, uint32_t> readPaletteStepValue(const EffectParameterValue& value,
                                                                     EffectRenderingContext& context)
{
    (void)context;

    if (const int32_t* concreteValue = std::get_if<int32_t>(&value))
    {
        static constexpr int32_t MaxPaletteStep =
            static_cast<int32_t>(static_cast<size_t>(PicoLED::PaletteDomainMaxIndex) >
                                         static_cast<size_t>(std::numeric_limits<int32_t>::max())
                                     ? std::numeric_limits<int32_t>::max()
                                     : static_cast<int32_t>(PicoLED::PaletteDomainMaxIndex));
        return {true, static_cast<uint32_t>(std::clamp<int32_t>(*concreteValue, 0, MaxPaletteStep))};
    }

    return {false, 0U};
}

template <typename TSettings>
[[nodiscard]] lw::colors::palettes::PaletteSampleOptions<Color> samplingOptionsForRender(const TSettings& settings,
                                                                                         const size_t pixelCount)
{
    lw::colors::palettes::PaletteSampleOptions<Color> options{};

    if constexpr (requires(const TSettings candidate) { candidate.samplingOptions; })
    {
        options = settings.samplingOptions;
    }

    if constexpr (requires(const TSettings candidate) { candidate.scalePalette; })
    {
        options.scaledSampleCount = settings.scalePalette ? pixelCount : 0U;
    }

    return options;
}

} // namespace PicoLED::Render::EffectsHelper
