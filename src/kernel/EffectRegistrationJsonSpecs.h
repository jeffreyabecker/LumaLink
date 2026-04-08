#pragma once

#include <array>
#include <tuple>

#include <json.h>

#include "kernel/EffectRegistration.h"

template <> struct lumalink::json::traits::enum_strings<lumalink::render::EffectParameterValueType>
{
    static constexpr std::array<lumalink::json::traits::enum_mapping_entry<lumalink::render::EffectParameterValueType>,
                                5>
        values{{
            {"integer", lumalink::render::EffectParameterValueType::Integer},
            {"float", lumalink::render::EffectParameterValueType::Float},
            {"boolean", lumalink::render::EffectParameterValueType::Boolean},
            {"enum", lumalink::render::EffectParameterValueType::Enum},
            {"color", lumalink::render::EffectParameterValueType::Color},
        }};
};

template <> struct lumalink::json::traits::enum_strings<lumalink::render::EffectParameterControlType>
{
    static constexpr std::array<
        lumalink::json::traits::enum_mapping_entry<lumalink::render::EffectParameterControlType>, 6>
        values{{
            {"auto", lumalink::render::EffectParameterControlType::Auto},
            {"slider", lumalink::render::EffectParameterControlType::Slider},
            {"numeric", lumalink::render::EffectParameterControlType::Numeric},
            {"color-picker", lumalink::render::EffectParameterControlType::ColorPicker},
            {"radio", lumalink::render::EffectParameterControlType::Radio},
            {"select", lumalink::render::EffectParameterControlType::Select},
        }};
};

template <> struct lumalink::json::traits::object_fields<lumalink::render::EffectParameterOption>
{
    static constexpr auto members = std::make_tuple(&lumalink::render::EffectParameterOption::id,
                                                    &lumalink::render::EffectParameterOption::displayName);
};

template <> struct lumalink::json::traits::object_fields<lumalink::render::EffectParameterDescriptor>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::EffectParameterDescriptor::id, &lumalink::render::EffectParameterDescriptor::displayName,
        &lumalink::render::EffectParameterDescriptor::icon, &lumalink::render::EffectParameterDescriptor::valueType,
        &lumalink::render::EffectParameterDescriptor::controlType,
        &lumalink::render::EffectParameterDescriptor::initialValue,
        &lumalink::render::EffectParameterDescriptor::minValue, &lumalink::render::EffectParameterDescriptor::maxValue,
        &lumalink::render::EffectParameterDescriptor::options, &lumalink::render::EffectParameterDescriptor::unit);
};

namespace lumalink::render
{

using EffectParameterValueTypeSpec = lumalink::json::spec::enum_string<EffectParameterValueType>;
using EffectParameterControlTypeSpec = lumalink::json::spec::enum_string<EffectParameterControlType>;
using EffectParameterOptionSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>>;
using EffectParameterValueSpec =
    lumalink::json::spec::one_of<lumalink::json::spec::integer<>, lumalink::json::spec::number<>,
                                 lumalink::json::spec::boolean<>, lumalink::json::spec::string<>>;
using EffectParameterNumericValueSpec =
    lumalink::json::spec::one_of<lumalink::json::spec::integer<>, lumalink::json::spec::number<>>;
using EffectParameterDescriptorSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"icon", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"valueType", EffectParameterValueTypeSpec>,
    lumalink::json::spec::field<"controlType", EffectParameterControlTypeSpec>,
    lumalink::json::spec::field<"initialValue", EffectParameterValueSpec>,
    lumalink::json::spec::field<"minValue", EffectParameterNumericValueSpec>,
    lumalink::json::spec::field<"maxValue", EffectParameterNumericValueSpec>,
    lumalink::json::spec::field<"options", lumalink::json::spec::array_of<EffectParameterOptionSpec>>,
    lumalink::json::spec::field<"unit", lumalink::json::spec::optional<lumalink::json::spec::string<>>>>;

} // namespace lumalink::render
