#pragma once

#include <algorithm>
#include <cstdint>
#include <type_traits>
#include <utility>

#include <boost/pfr/core.hpp>
#include <boost/pfr/tuple_size.hpp>

#include "modules/effects_core/firmware/effects/EffectsHelper.h"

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

