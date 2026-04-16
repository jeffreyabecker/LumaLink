#pragma once

#include <algorithm>
#include <cstdint>
#include <string_view>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/FixedPoint.h"
#include "render/EffectParameters.h"

namespace lumalink::render::effects_helper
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

inline lw::colors::palettes::PaletteSampleOptions<lw::Color> makeDefaultSampleOptions()
{
    lw::colors::palettes::PaletteSampleOptions<lw::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    return options;
}

inline rendering_rate_t rateFromCycleDurationSeconds(const float seconds, const EffectRenderingContext& context = {})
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

template <typename TSettings>
lw::colors::palettes::PaletteSampleOptions<lw::Color> samplingOptionsForRender(const TSettings& settings,
                                                                                const size_t pixelCount)
{
    lw::colors::palettes::PaletteSampleOptions<lw::Color> options{};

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

} // namespace lumalink::render::effects_helper