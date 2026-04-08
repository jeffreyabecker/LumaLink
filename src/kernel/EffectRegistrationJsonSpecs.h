#pragma once

#include <array>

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

namespace lumalink::render
{

using EffectParameterValueTypeSpec = lumalink::json::spec::enum_string<EffectParameterValueType>;
using EffectParameterControlTypeSpec = lumalink::json::spec::enum_string<EffectParameterControlType>;
using EffectParameterValueSpec =
    lumalink::json::spec::one_of<lumalink::json::spec::integer<>, lumalink::json::spec::number<>,
                                 lumalink::json::spec::boolean<>, lumalink::json::spec::string<>>;
using EffectParameterNumericValueSpec =
    lumalink::json::spec::one_of<lumalink::json::spec::integer<>, lumalink::json::spec::number<>>;

} // namespace lumalink::render
