#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <tuple>
#include <type_traits>
#include <utility>

#include <boost/pfr/core.hpp>
#include <boost/pfr/tuple_size.hpp>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/FixedQ.h"
#include "render/BaseEffect.h"
#include "render/EffectParameters.h"
#include "render/PaletteDomainCompat.h"

namespace lumalink::effects
{

using rendering_rate_t = FixedQ<21U, 10U, int32_t>;

namespace detail
{

inline constexpr uint32_t RateFractionalBits = static_cast<uint32_t>(rendering_rate_t::kFractionalBits);
inline constexpr rendering_rate_t::underlying_type RateScale = rendering_rate_t::kScale;

inline constexpr int64_t rateMagnitude(const rendering_rate_t rate)
{
    return rate.magnitude();
}

} // namespace detail

inline constexpr uint32_t DefaultPaletteStep = 1U;
inline constexpr uint32_t DefaultScheduleHintDensity = 48U;

inline constexpr rendering_rate_t rateFromWholeUnits(const int32_t integerRate)
{
    return rendering_rate_t::fromInteger(integerRate);
}

inline rendering_rate_t rateFromFloatUnits(const float floatRate)
{
    return rendering_rate_t::fromFloat(floatRate);
}

inline lw::colors::palettes::PaletteSampleOptions<lw::Color> makeDefaultSampleOptions()
{
    lw::colors::palettes::PaletteSampleOptions<lw::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    return options;
}

inline rendering_rate_t rateFromCycleDurationSeconds(const float seconds,
                                                     const render::EffectRenderingContext& context = {})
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

inline int64_t computeRateIncrement(const uint32_t tickDelta, const rendering_rate_t rate)
{
    return (static_cast<int64_t>(tickDelta) * static_cast<int64_t>(rate.rawValue())) >> detail::RateFractionalBits;
}

inline uint16_t computeTickCyclePhaseU16(const render::EffectRenderingContext& timingContext,
                                         const rendering_rate_t rate)
{
    return static_cast<uint16_t>(computeRateIncrement(timingContext.tickIndex, rate));
}

inline size_t computeTickPalettePhaseIndex(const render::EffectRenderingContext& timingContext,
                                           const rendering_rate_t rate, const uint16_t phaseOffsetFraction = 0U)
{
    static constexpr size_t PaletteDomainSize = static_cast<size_t>(lumalink::PaletteDomainMaxIndex) + 1U;
    const size_t phaseOffset =
        (static_cast<uint64_t>(phaseOffsetFraction) * static_cast<uint64_t>(PaletteDomainSize - 1U) + 32767ULL) /
        65535ULL;

    const uint16_t phaseU16 = static_cast<uint16_t>(computeRateIncrement(timingContext.tickIndex, rate));
    const size_t animatedPhase =
        static_cast<size_t>(static_cast<uint64_t>(phaseU16) * static_cast<uint64_t>(PaletteDomainSize) / 65536ULL);
    return (phaseOffset + animatedPhase) % PaletteDomainSize;
}

inline uint32_t computeRateBasedScheduleHint(const rendering_rate_t rate,
                                             const uint32_t densityDivisor = DefaultScheduleHintDensity)
{
    if (rate.isZero())
    {
        return 1U;
    }

    const uint64_t magnitude = static_cast<uint64_t>(detail::rateMagnitude(rate));
    const uint64_t cycleTicks = ((65536ULL * static_cast<uint64_t>(detail::RateScale)) + magnitude - 1ULL) / magnitude;
    return std::max(uint32_t{1U}, static_cast<uint32_t>(cycleTicks / densityDivisor));
}

inline constexpr uint16_t sanitizeUnitIntervalU16(const float value)
{
    const float clamped = std::clamp(value, 0.0f, 1.0f);
    return static_cast<uint16_t>((clamped * 65535.0f) + 0.5f);
}

inline uint16_t scaleUnitU16(const uint16_t value, const uint16_t factor)
{
    return static_cast<uint16_t>((static_cast<uint32_t>(value) * static_cast<uint32_t>(factor) + 32767U) / 65535U);
}

inline uint16_t interpolateUnitU16(const uint16_t start, const uint16_t end, const uint16_t factor)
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

inline uint16_t smoothstepUnitU16(const uint16_t progress)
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

inline uint16_t scaleRatioToU16(const uint32_t numerator, const uint32_t denominator)
{
    if (denominator == 0 || numerator == 0)
    {
        return 0;
    }

    const uint32_t remainder = numerator % denominator;
    const uint64_t scaled = (static_cast<uint64_t>(remainder) * 65535ULL) + static_cast<uint64_t>(denominator / 2U);
    return static_cast<uint16_t>(scaled / static_cast<uint64_t>(denominator));
}

inline uint16_t scaleClosedRatioToU16(const uint32_t numerator, const uint32_t denominator)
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

} // namespace lumalink::effects

namespace lumalink::effects::normalization
{

namespace detail
{

using rendering_rate_t = lumalink::effects::FixedQ<21U, 10U, int32_t>;

} // namespace detail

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
        static_assert(std::is_same_v<TTarget, detail::rendering_rate_t>,
                      "rate_from_cycle_duration_seconds targets rendering_rate_t");

        return lumalink::effects::rateFromCycleDurationSeconds(static_cast<float>(value), context);
    }
};

template <typename TSource> struct unit_interval
{
    template <typename TTarget> static TTarget normalize(const TSource& value, const render::EffectRenderingContext&)
    {
        const TSource clampedValue = std::clamp(value, static_cast<TSource>(0), static_cast<TSource>(1));

        if constexpr (std::is_same_v<TTarget, uint16_t>)
        {
            return lumalink::effects::sanitizeUnitIntervalU16(static_cast<float>(clampedValue));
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
        return static_cast<TTarget>(std::clamp(value, static_cast<TValue>(MinValue), static_cast<TValue>(MaxValue)));
    }
};

template <typename> inline constexpr bool always_false_v = false;

template <typename TPublic, typename TNormalized, typename TSpec, std::size_t... TIndices>
TNormalized normalizeImpl(const TPublic& settings, const render::EffectRenderingContext& context,
                          std::index_sequence<TIndices...>)
{
    using RuleTuple = typename TSpec::rules;
    return TNormalized{std::tuple_element_t<TIndices, RuleTuple>::template normalize<
        std::remove_cvref_t<decltype(boost::pfr::get<TIndices>(std::declval<TNormalized&>()))>>(
        boost::pfr::get<TIndices>(settings), context)...};
}

template <typename TPublic, typename TNormalized, typename TSpec> consteval void validateLayout()
{
    constexpr std::size_t publicFieldCount = boost::pfr::tuple_size_v<TPublic>;
    constexpr std::size_t normalizedFieldCount = boost::pfr::tuple_size_v<TNormalized>;

    static_assert(publicFieldCount == normalizedFieldCount,
                  "public and normalized settings must expose the same field count");
    static_assert(publicFieldCount == TSpec::fieldCount,
                  "normalization spec field count must match settings field count");
}

template <typename TNormalized, typename TSpec, typename TPublic>
TNormalized normalize(const TPublic& settings, const lumalink::render::EffectRenderingContext& context = {})
{
    validateLayout<TPublic, TNormalized, TSpec>();
    return normalizeImpl<TPublic, TNormalized, TSpec>(settings, context,
                                                      std::make_index_sequence<boost::pfr::tuple_size_v<TPublic>>{});
}

} // namespace lumalink::effects::normalization
