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

    EffectParameterOption() = default;

    EffectParameterOption(std::string optionId, std::string optionDisplayName)
        : id(std::move(optionId)), displayName(std::move(optionDisplayName))
    {
    }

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

struct EffectParameterValueTypeCodec : json::enum_codec<EffectParameterValueTypeCodec, EffectParameterValueType>
{
    static constexpr std::array<json::traits::enum_mapping_entry<EffectParameterValueType>, 5> values{{
        {"integer", EffectParameterValueType::Integer},
        {"float", EffectParameterValueType::Float},
        {"boolean", EffectParameterValueType::Boolean},
        {"enum", EffectParameterValueType::Enum},
        {"color", EffectParameterValueType::Color},
    }};
};

struct EffectParameterControlTypeCodec : json::enum_codec<EffectParameterControlTypeCodec, EffectParameterControlType>
{
    static constexpr std::array<json::traits::enum_mapping_entry<EffectParameterControlType>, 6> values{{
        {"auto", EffectParameterControlType::Auto},
        {"slider", EffectParameterControlType::Slider},
        {"numeric", EffectParameterControlType::Numeric},
        {"color-picker", EffectParameterControlType::ColorPicker},
        {"radio", EffectParameterControlType::Radio},
        {"select", EffectParameterControlType::Select},
    }};
};

using EffectParameterValueTypeSpec = json::spec::enum_string<EffectParameterValueTypeCodec>;
using EffectParameterControlTypeSpec = json::spec::enum_string<EffectParameterControlTypeCodec>;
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
