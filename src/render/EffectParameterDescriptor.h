#pragma once

#include <optional>
#include <string>
#include <vector>

#include "render/EffectParameters.h"

namespace lumalink::render
{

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

