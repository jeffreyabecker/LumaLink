#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include "render/EffectParameters.h"
#include "render/PaletteDomainCompat.h"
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
[[nodiscard]] inline uint32_t sanitizePaletteStep(const int32_t value)
{
    static constexpr int32_t MaxPaletteStep = static_cast<int32_t>(
        static_cast<size_t>(PicoLED::PaletteDomainMaxIndex) > static_cast<size_t>(std::numeric_limits<int32_t>::max())
            ? std::numeric_limits<int32_t>::max()
            : static_cast<int32_t>(PicoLED::PaletteDomainMaxIndex));
    return static_cast<uint32_t>(std::clamp<int32_t>(value, 0, MaxPaletteStep));
}

template <typename TSettings>
[[nodiscard]] bool applyRateParameters(const std::string_view parameterId, const EffectParameterValue& value,
                                       TSettings& settings)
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

            return true;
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

            return true;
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

            return true;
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

            return true;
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

            return true;
        }
    }

    return false;
}

template <typename TSettings>
[[nodiscard]] bool applyUnitIntervalParameters(const std::string_view parameterId, const EffectParameterValue& value,
                                               TSettings& settings)
{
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

            return true;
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

            return true;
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

            return true;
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

            return true;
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

            return true;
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

            return true;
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

            return true;
        }
    }

    return false;
}

template <typename TSettings>
[[nodiscard]] bool applyWaveformParameters(const std::string_view parameterId, const EffectParameterValue& value,
                                           TSettings& settings)
{
    if constexpr (requires(TSettings candidate, const uint16_t parsed) { candidate.minimumLevel = parsed; })
    {
        if (parameterId == MinimumLevelParameterId)
        {
            if (const float* concreteValue = std::get_if<float>(&value))
            {
                settings.minimumLevel = sanitizeWaveformFractionU16(*concreteValue);
            }

            return true;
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

            return true;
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

            return true;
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

            return true;
        }
    }

    return false;
}

template <typename TSettings>
[[nodiscard]] bool applyEnumParameters(const std::string_view parameterId, const EffectParameterValue& value,
                                       TSettings& settings)
{
    if constexpr (requires(TSettings candidate, const BackgroundMode parsed) { candidate.backgroundMode = parsed; })
    {
        if (parameterId == BackgroundModeParameterId)
        {
            if (const std::string* concreteValue = std::get_if<std::string>(&value))
            {
                settings.backgroundMode = parseBackgroundMode(*concreteValue);
            }

            return true;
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

            return true;
        }
    }

    return false;
}

template <typename TSettings>
[[nodiscard]] bool applyPaletteSamplingParameters(const std::string_view parameterId,
                                                  const EffectParameterValue& value, TSettings& settings)
{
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

            return true;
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

            return true;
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

            return true;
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

            return true;
        }
    }

    return false;
}

template <typename TSettings> class SettingsApplicator
{
  public:
    explicit SettingsApplicator(EffectRenderingContext& context) : context_(context) {}

    TSettings apply(const EffectParameterSet& parameters, TSettings settings = {}) const
    {
        return applySettingsFromParameters(parameters, context_, settings);
    }
    EffectRenderingContext& context_;
};

template <typename TSettings>
[[nodiscard]] TSettings applySettingsFromParameters(const EffectParameterSet& parameters,
                                                    EffectRenderingContext& context, TSettings settings = {})
{
    (void)context;
    for (const auto& [parameterId, value] : parameters)
    {
        if (applyRateParameters(parameterId, value, settings))
        {
            continue;
        }

        if (applyUnitIntervalParameters(parameterId, value, settings))
        {
            continue;
        }

        if (applyWaveformParameters(parameterId, value, settings))
        {
            continue;
        }

        if (applyEnumParameters(parameterId, value, settings))
        {
            continue;
        }

        if (applyPaletteSamplingParameters(parameterId, value, settings))
        {
            continue;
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
[[nodiscard]] TSettings fillSettingsFromParameters(const EffectParameterSet& parameters,
                                                   EffectRenderingContext& context, TSettings settings = {})
{
    return applySettingsFromParameters(parameters, context, std::move(settings));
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

} // namespace PicoLED::Render::EffectsHelper
