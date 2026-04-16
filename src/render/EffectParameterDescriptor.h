#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

#include <LumaLinkJson.h>

#include "IdSpec.h"
#include "render/EffectParameters.h"

namespace lumalink::render
{

using EffectParameterNumericValue = std::variant<int32_t, float>;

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

struct EffectParameterDescriptor
{
    std::string id{};
    std::string displayName{};
    std::string icon{};
    EffectParameterValueType valueType = EffectParameterValueType::Integer;
    EffectParameterControlType controlType = EffectParameterControlType::Auto;
    EffectParameterValue initialValue = int32_t{0};
    EffectParameterNumericValue minValue = int32_t{0};
    EffectParameterNumericValue maxValue = int32_t{255};
    std::vector<EffectParameterOption> options{};
    std::optional<std::string> unit{};

    bool operator==(const EffectParameterDescriptor& other) const = default;

    bool isValid() const
    {
        if (id.empty() || displayName.empty())
        {
            return false;
        }

        switch (controlType)
        {
            case EffectParameterControlType::Auto:
                break;

            case EffectParameterControlType::Slider:
            case EffectParameterControlType::Numeric:
                if (valueType != EffectParameterValueType::Integer && valueType != EffectParameterValueType::Float)
                {
                    return false;
                }
                break;

            case EffectParameterControlType::ColorPicker:
                if (valueType != EffectParameterValueType::Color)
                {
                    return false;
                }
                break;

            case EffectParameterControlType::Radio:
            case EffectParameterControlType::Select:
                if (valueType != EffectParameterValueType::Enum || options.empty())
                {
                    return false;
                }
                break;
        }

        if (valueType == EffectParameterValueType::Enum && options.empty())
        {
            return false;
        }

        switch (valueType)
        {
            case EffectParameterValueType::Integer:
                return std::holds_alternative<int32_t>(initialValue);

            case EffectParameterValueType::Float:
                return std::holds_alternative<float>(initialValue);

            case EffectParameterValueType::Boolean:
                return std::holds_alternative<bool>(initialValue);

            case EffectParameterValueType::Enum:
            case EffectParameterValueType::Color:
                return std::holds_alternative<std::string>(initialValue);
        }

        return false;
    }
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
using EffectParameterDescriptorSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"id", IdSpec>,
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

