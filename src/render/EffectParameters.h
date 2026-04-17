#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <LumaLinkJson.h>

#include "IdSpec.h"
#include "render/RenderTiming.h"

namespace lumalink::render
{

struct EffectRenderingContext
{
    // Deterministic per-segment render sequence counter.
    uint32_t renderSequence = 0U;

    // Effect-facing render position in fixed ticks.
    uint32_t tickIndex = 0U;

    // Number of ticks elapsed since the previous completed render.
    uint32_t tickDelta = 0U;

    // Target duration of one render tick in milliseconds.
    uint32_t millisecondsPerTick = RenderTickPeriodMs;
};

using EffectParameterValue = std::variant<int32_t, float, bool, std::string>;
using EffectParameterNumericValue = std::variant<int32_t, float>;
using EffectParameterSet = std::span<std::pair<std::string_view, EffectParameterValue>>;

enum class EffectParameterValueType : uint8_t
{
    Integer,
    Float,
    Boolean,
    Enum,
    Color,
};

enum class EffectParameterControlType : uint8_t
{
    Auto,
    Slider,
    Numeric,
    ColorPicker,
    Radio,
    Select,
};

struct EffectParameterOption
{
    std::string id{};
    std::string displayName{};

    bool operator==(const EffectParameterOption& other) const = default;
};

using EffectParameterValueTypeSpec = lumalink::json::spec::enum_string<
    EffectParameterValueType,
    lumalink::json::spec::enum_values<
        lumalink::json::spec::enum_value<
            EffectParameterValueType::Integer,
            "integer",
            lumalink::json::schema_meta::title<"Integer">>,
        lumalink::json::spec::enum_value<
            EffectParameterValueType::Float,
            "float",
            lumalink::json::schema_meta::title<"Float">>,
        lumalink::json::spec::enum_value<
            EffectParameterValueType::Boolean,
            "boolean",
            lumalink::json::schema_meta::title<"Boolean">>,
        lumalink::json::spec::enum_value<
            EffectParameterValueType::Enum,
            "enum",
            lumalink::json::schema_meta::title<"Enum">>,
        lumalink::json::spec::enum_value<
            EffectParameterValueType::Color,
            "color",
            lumalink::json::schema_meta::title<"Color">>>>;

using EffectParameterControlTypeSpec = lumalink::json::spec::enum_string<
    EffectParameterControlType,
    lumalink::json::spec::enum_values<
        lumalink::json::spec::enum_value<
            EffectParameterControlType::Auto,
            "auto",
            lumalink::json::schema_meta::title<"Auto">>,
        lumalink::json::spec::enum_value<
            EffectParameterControlType::Slider,
            "slider",
            lumalink::json::schema_meta::title<"Slider">>,
        lumalink::json::spec::enum_value<
            EffectParameterControlType::Numeric,
            "numeric",
            lumalink::json::schema_meta::title<"Numeric">>,
        lumalink::json::spec::enum_value<
            EffectParameterControlType::ColorPicker,
            "color-picker",
            lumalink::json::schema_meta::title<"Color Picker">>,
        lumalink::json::spec::enum_value<
            EffectParameterControlType::Radio,
            "radio",
            lumalink::json::schema_meta::title<"Radio">>,
        lumalink::json::spec::enum_value<
            EffectParameterControlType::Select,
            "select",
            lumalink::json::schema_meta::title<"Select">>>>;

using EffectParameterOptionSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"id", IdSpec>,
                                 lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>>;

using EffectParameterValueSpec =
    lumalink::json::spec::one_of<lumalink::json::spec::integer<>, lumalink::json::spec::number<>,
                                 lumalink::json::spec::boolean<>, lumalink::json::spec::string<>>;

using EffectParameterNumericValueSpec =
    lumalink::json::spec::one_of<lumalink::json::spec::integer<>, lumalink::json::spec::number<>>;

} // namespace lumalink::render
