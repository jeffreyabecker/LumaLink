#pragma once

#include <LumaLinkJson.h>

#include <algorithm>
#include <cstdint>
#include <tuple>
#include <type_traits>
#include <utility>

#include <boost/pfr/core.hpp>
#include <boost/pfr/tuple_size.hpp>

#include "modules/effects_core/firmware/effects/BackgroundMode.h"
#include "modules/effects_core/firmware/effects/EffectsHelper.h"
#include "modules/effects_core/firmware/effects/SampleOptionsSpec.h"
#include "modules/effects_core/firmware/effects/TravelMode.h"
#include "modules/effects_core/firmware/effects/Waveform.h"
#include "render/PaletteDomainCompat.h"

namespace lumalink::effect::normalization
{

template <typename... TRules> struct spec
{
    using rules = std::tuple<TRules...>;
    static constexpr std::size_t fieldCount = sizeof...(TRules);
};

struct rate_from_cycle_duration_seconds
{
    template <typename TTarget, typename TSource>
    static TTarget normalize(const TSource& value, const render::EffectRenderingContext& context)
    {
        static_assert(std::is_same_v<TTarget, render::effects_helper::rendering_rate_t>,
                      "rate_from_cycle_duration_seconds targets rendering_rate_t");

        return render::effects_helper::rateFromCycleDurationSeconds(static_cast<float>(value), context);
    }
};

template <typename TSource> struct unit_interval
{
    template <typename TTarget>
    static TTarget normalize(const TSource& value, const render::EffectRenderingContext&)
    {
        const TSource clampedValue = std::clamp(value, static_cast<TSource>(0), static_cast<TSource>(1));

        if constexpr (std::is_same_v<TTarget, uint16_t>)
        {
            return render::effects_helper::sanitizeUnitIntervalU16(static_cast<float>(clampedValue));
        }
        else if constexpr (std::is_floating_point_v<TTarget>)
        {
            return static_cast<TTarget>(clampedValue);
        }
        else
        {
            static_assert(std::is_same_v<TTarget, void>, "unit_interval supports uint16_t and floating-point targets");
        }
    }
};

template <typename TValue> struct passthrough
{
    template <typename TTarget>
    static constexpr TTarget normalize(const TValue& value, const render::EffectRenderingContext&)
    {
        static_assert(std::is_convertible_v<TValue, TTarget>, "passthrough requires convertible source and target");
        return static_cast<TTarget>(value);
    }
};

template <typename TValue, auto MinValue, auto MaxValue> struct clamp
{
    template <typename TTarget>
    static constexpr TTarget normalize(const TValue& value, const render::EffectRenderingContext&)
    {
        return static_cast<TTarget>(
            std::clamp(value, static_cast<TValue>(MinValue), static_cast<TValue>(MaxValue)));
    }
};

namespace detail
{

template <typename> inline constexpr bool always_false_v = false;

template <typename TPublic, typename TNormalized, typename TSpec, std::size_t... TIndices>
TNormalized normalizeImpl(const TPublic& settings, const render::EffectRenderingContext& context,
                          std::index_sequence<TIndices...>)
{
    using RuleTuple = typename TSpec::rules;
    return TNormalized{
        std::tuple_element_t<TIndices, RuleTuple>::template normalize<
            std::remove_cvref_t<decltype(boost::pfr::get<TIndices>(std::declval<TNormalized&>()))>>(
            boost::pfr::get<TIndices>(settings), context)...};
}

template <typename TPublic, typename TNormalized, typename TSpec>
consteval void validateLayout()
{
    constexpr std::size_t publicFieldCount = boost::pfr::tuple_size_v<TPublic>;
    constexpr std::size_t normalizedFieldCount = boost::pfr::tuple_size_v<TNormalized>;

    static_assert(publicFieldCount == normalizedFieldCount,
                  "public and normalized settings must expose the same field count");
    static_assert(publicFieldCount == TSpec::fieldCount,
                  "normalization spec field count must match settings field count");
}

} // namespace detail

template <typename TNormalized, typename TSpec, typename TPublic>
TNormalized normalize(const TPublic& settings, const render::EffectRenderingContext& context = {})
{
    detail::validateLayout<TPublic, TNormalized, TSpec>();
    return detail::normalizeImpl<TPublic, TNormalized, TSpec>(
        settings, context, std::make_index_sequence<boost::pfr::tuple_size_v<TPublic>>{});
}

} // namespace lumalink::effect::normalization

namespace lumalink::render
{

using EffectPaletteSampleOptions = lw::colors::palettes::PaletteSampleOptions<lw::Color>;

struct FillEffectSettingsPublic
{
    float scrollDurationSeconds;
    EffectPaletteSampleOptions samplingOptions;
    bool scalePalette;
    uint32_t paletteStep;
};

struct FillEffectSettingsNormalized
{
    effects_helper::rendering_rate_t scrollRate;
    EffectPaletteSampleOptions samplingOptions;
    bool scalePalette;
    uint32_t paletteStep;
};

using FillEffectSettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"scrollDurationSeconds", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"samplingOptions", lumalink::effect::SampleOptionsSpec>,
    lumalink::json::spec::field<"scalePalette", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using FillEffectSettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::rate_from_cycle_duration_seconds,
    lumalink::effect::normalization::passthrough<EffectPaletteSampleOptions>,
    lumalink::effect::normalization::passthrough<bool>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

struct ColorLoopSettingsPublic
{
    float scrollDurationSeconds;
    float phaseOffsetFraction;
    bool scalePalette;
    uint32_t paletteStep;
};

struct ColorLoopSettingsNormalized
{
    effects_helper::rendering_rate_t scrollRate;
    uint16_t phaseOffsetFraction;
    bool scalePalette;
    uint32_t paletteStep;
};

using ColorLoopSettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"scrollDurationSeconds", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"phaseOffsetFraction", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"scalePalette", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using ColorLoopSettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::rate_from_cycle_duration_seconds,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::passthrough<bool>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

struct ComplementOverlaySettingsPublic
{
    float blendAmount;
    bool rgbOnly;
    uint32_t paletteStep;
};

struct ComplementOverlaySettingsNormalized
{
    uint16_t blendAmount;
    bool rgbOnly;
    uint32_t paletteStep;
};

using ComplementOverlaySettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"blendAmount", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"rgbOnly", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using ComplementOverlaySettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::passthrough<bool>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

struct IntensityInTimeOverlaySettingsPublic
{
    float cycleDurationSeconds;
    effects_helper::Waveform waveform;
    float phaseOffsetFraction;
    float phaseSkew;
    float minimumLevel;
    float maximumLevel;
    effects_helper::BackgroundMode backgroundMode;
    uint32_t paletteStep;
};

struct IntensityInTimeOverlaySettingsNormalized
{
    effects_helper::rendering_rate_t cycleRate;
    effects_helper::Waveform waveform;
    uint16_t phaseOffsetFraction;
    uint16_t phaseSkew;
    uint16_t minimumLevel;
    uint16_t maximumLevel;
    effects_helper::BackgroundMode backgroundMode;
    uint32_t paletteStep;
};

using IntensityInTimeOverlaySettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"cycleDurationSeconds", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"waveform", effects_helper::WaveformSpec>,
    lumalink::json::spec::field<"phaseOffsetFraction", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"phaseSkew", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"minimumLevel", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"maximumLevel", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"backgroundMode", effects_helper::BackgroundModeSpec>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using IntensityInTimeOverlaySettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::rate_from_cycle_duration_seconds,
    lumalink::effect::normalization::passthrough<effects_helper::Waveform>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::passthrough<effects_helper::BackgroundMode>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

struct IntensityInSpaceOverlaySettingsPublic
{
    float driftDurationSeconds;
    float phaseOffsetFraction;
    float phaseSkew;
    float minimumLevel;
    float maximumLevel;
    effects_helper::Waveform waveform;
    effects_helper::BackgroundMode backgroundMode;
    uint32_t paletteStep;
};

struct IntensityInSpaceOverlaySettingsNormalized
{
    effects_helper::rendering_rate_t driftRate;
    uint16_t phaseOffsetFraction;
    uint16_t phaseSkew;
    uint16_t minimumLevel;
    uint16_t maximumLevel;
    effects_helper::Waveform waveform;
    effects_helper::BackgroundMode backgroundMode;
    uint32_t paletteStep;
};

using IntensityInSpaceOverlaySettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"driftDurationSeconds", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"phaseOffsetFraction", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"phaseSkew", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"minimumLevel", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"maximumLevel", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"waveform", effects_helper::WaveformSpec>,
    lumalink::json::spec::field<"backgroundMode", effects_helper::BackgroundModeSpec>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using IntensityInSpaceOverlaySettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::rate_from_cycle_duration_seconds,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::passthrough<effects_helper::Waveform>,
    lumalink::effect::normalization::passthrough<effects_helper::BackgroundMode>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

struct SparkleOverlaySettingsPublic
{
    float churnDurationSeconds;
    float density;
    effects_helper::BackgroundMode backgroundMode;
    float backgroundLevel;
    uint32_t paletteStep;
};

struct SparkleOverlaySettingsNormalized
{
    effects_helper::rendering_rate_t churnRate;
    uint16_t density;
    effects_helper::BackgroundMode backgroundMode;
    uint16_t backgroundLevel;
    uint32_t paletteStep;
};

using SparkleOverlaySettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"churnDurationSeconds", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"density", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"backgroundMode", effects_helper::BackgroundModeSpec>,
    lumalink::json::spec::field<"backgroundLevel", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using SparkleOverlaySettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::rate_from_cycle_duration_seconds,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::passthrough<effects_helper::BackgroundMode>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

struct FlickerOverlaySettingsPublic
{
    float cycleDurationSeconds;
    float flickerDepth;
    float density;
    effects_helper::BackgroundMode backgroundMode;
    uint32_t paletteStep;
};

struct FlickerOverlaySettingsNormalized
{
    effects_helper::rendering_rate_t cycleRate;
    uint16_t flickerDepth;
    uint16_t density;
    effects_helper::BackgroundMode backgroundMode;
    uint32_t paletteStep;
};

using FlickerOverlaySettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"cycleDurationSeconds", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"flickerDepth", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"density", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"backgroundMode", effects_helper::BackgroundModeSpec>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using FlickerOverlaySettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::rate_from_cycle_duration_seconds,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::passthrough<effects_helper::BackgroundMode>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

struct WipeTravelEffectSettingsPublic
{
    float travelDurationSeconds;
    float edgeSoftness;
    effects_helper::BackgroundMode backgroundMode;
    effects_helper::TravelMode travelMode;
    EffectPaletteSampleOptions samplingOptions;
    bool scalePalette;
    uint32_t paletteStep;
};

struct WipeTravelEffectSettingsNormalized
{
    effects_helper::rendering_rate_t travelRate;
    uint16_t edgeSoftness;
    effects_helper::BackgroundMode backgroundMode;
    effects_helper::TravelMode travelMode;
    EffectPaletteSampleOptions samplingOptions;
    bool scalePalette;
    uint32_t paletteStep;
};

using WipeTravelEffectSettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"travelDurationSeconds", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"edgeSoftness", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"backgroundMode", effects_helper::BackgroundModeSpec>,
    lumalink::json::spec::field<"travelMode", effects_helper::TravelModeSpec>,
    lumalink::json::spec::field<"samplingOptions", lumalink::effect::SampleOptionsSpec>,
    lumalink::json::spec::field<"scalePalette", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using WipeTravelEffectSettingsNormalizationSpec = lumalink::effect::normalization::spec<
    lumalink::effect::normalization::rate_from_cycle_duration_seconds,
    lumalink::effect::normalization::unit_interval<float>,
    lumalink::effect::normalization::passthrough<effects_helper::BackgroundMode>,
    lumalink::effect::normalization::passthrough<effects_helper::TravelMode>,
    lumalink::effect::normalization::passthrough<EffectPaletteSampleOptions>,
    lumalink::effect::normalization::passthrough<bool>,
    lumalink::effect::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

} // namespace lumalink::render

template <> struct lumalink::json::traits::object_fields<lumalink::render::FillEffectSettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::FillEffectSettingsPublic::scrollDurationSeconds,
        &lumalink::render::FillEffectSettingsPublic::samplingOptions,
        &lumalink::render::FillEffectSettingsPublic::scalePalette,
        &lumalink::render::FillEffectSettingsPublic::paletteStep);
};

template <> struct lumalink::json::traits::object_fields<lumalink::render::ColorLoopSettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::ColorLoopSettingsPublic::scrollDurationSeconds,
        &lumalink::render::ColorLoopSettingsPublic::phaseOffsetFraction,
        &lumalink::render::ColorLoopSettingsPublic::scalePalette,
        &lumalink::render::ColorLoopSettingsPublic::paletteStep);
};

template <> struct lumalink::json::traits::object_fields<lumalink::render::ComplementOverlaySettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::ComplementOverlaySettingsPublic::blendAmount,
        &lumalink::render::ComplementOverlaySettingsPublic::rgbOnly,
        &lumalink::render::ComplementOverlaySettingsPublic::paletteStep);
};

template <> struct lumalink::json::traits::object_fields<lumalink::render::IntensityInTimeOverlaySettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::cycleDurationSeconds,
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::waveform,
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::phaseOffsetFraction,
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::phaseSkew,
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::minimumLevel,
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::maximumLevel,
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::backgroundMode,
        &lumalink::render::IntensityInTimeOverlaySettingsPublic::paletteStep);
};

template <> struct lumalink::json::traits::object_fields<lumalink::render::IntensityInSpaceOverlaySettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::driftDurationSeconds,
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::phaseOffsetFraction,
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::phaseSkew,
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::minimumLevel,
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::maximumLevel,
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::waveform,
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::backgroundMode,
        &lumalink::render::IntensityInSpaceOverlaySettingsPublic::paletteStep);
};

template <> struct lumalink::json::traits::object_fields<lumalink::render::SparkleOverlaySettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::SparkleOverlaySettingsPublic::churnDurationSeconds,
        &lumalink::render::SparkleOverlaySettingsPublic::density,
        &lumalink::render::SparkleOverlaySettingsPublic::backgroundMode,
        &lumalink::render::SparkleOverlaySettingsPublic::backgroundLevel,
        &lumalink::render::SparkleOverlaySettingsPublic::paletteStep);
};

template <> struct lumalink::json::traits::object_fields<lumalink::render::FlickerOverlaySettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::FlickerOverlaySettingsPublic::cycleDurationSeconds,
        &lumalink::render::FlickerOverlaySettingsPublic::flickerDepth,
        &lumalink::render::FlickerOverlaySettingsPublic::density,
        &lumalink::render::FlickerOverlaySettingsPublic::backgroundMode,
        &lumalink::render::FlickerOverlaySettingsPublic::paletteStep);
};

template <> struct lumalink::json::traits::object_fields<lumalink::render::WipeTravelEffectSettingsPublic>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::WipeTravelEffectSettingsPublic::travelDurationSeconds,
        &lumalink::render::WipeTravelEffectSettingsPublic::edgeSoftness,
        &lumalink::render::WipeTravelEffectSettingsPublic::backgroundMode,
        &lumalink::render::WipeTravelEffectSettingsPublic::travelMode,
        &lumalink::render::WipeTravelEffectSettingsPublic::samplingOptions,
        &lumalink::render::WipeTravelEffectSettingsPublic::scalePalette,
        &lumalink::render::WipeTravelEffectSettingsPublic::paletteStep);
};

