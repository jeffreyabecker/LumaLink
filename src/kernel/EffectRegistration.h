#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

#include <LumaLinkJson.h>

#include "render/BaseEffect.h"

namespace lumalink::render
{

using EffectId = std::string;
using EffectInstanceFactory = std::function<BaseEffectPtr()>;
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

enum class EffectStageKind : uint8_t
{
    Source,
    Filter,
};

namespace Detail
{

[[nodiscard]] inline const char* effectParameterValueTypeName(const EffectParameterValueType type)
{
    switch (type)
    {
        case EffectParameterValueType::Integer:
            return "integer";
        case EffectParameterValueType::Float:
            return "float";
        case EffectParameterValueType::Boolean:
            return "boolean";
        case EffectParameterValueType::Enum:
            return "enum";
        case EffectParameterValueType::Color:
            return "color";
    }

    return "integer";
}

[[nodiscard]] inline EffectParameterValueType effectParameterValueTypeFromString(const std::string_view type)
{
    if (type == "float")
    {
        return EffectParameterValueType::Float;
    }

    if (type == "boolean")
    {
        return EffectParameterValueType::Boolean;
    }

    if (type == "enum")
    {
        return EffectParameterValueType::Enum;
    }

    if (type == "color")
    {
        return EffectParameterValueType::Color;
    }

    return EffectParameterValueType::Integer;
}

[[nodiscard]] inline const char* effectParameterControlTypeName(const EffectParameterControlType type)
{
    switch (type)
    {
        case EffectParameterControlType::Auto:
            return "auto";
        case EffectParameterControlType::Slider:
            return "slider";
        case EffectParameterControlType::Numeric:
            return "numeric";
        case EffectParameterControlType::ColorPicker:
            return "color-picker";
        case EffectParameterControlType::Radio:
            return "radio";
        case EffectParameterControlType::Select:
            return "select";
    }

    return "auto";
}

[[nodiscard]] inline EffectParameterControlType effectParameterControlTypeFromString(const std::string_view type)
{
    if (type == "slider")
    {
        return EffectParameterControlType::Slider;
    }

    if (type == "numeric")
    {
        return EffectParameterControlType::Numeric;
    }

    if (type == "color-picker")
    {
        return EffectParameterControlType::ColorPicker;
    }

    if (type == "radio")
    {
        return EffectParameterControlType::Radio;
    }

    if (type == "select")
    {
        return EffectParameterControlType::Select;
    }

    return EffectParameterControlType::Auto;
}

inline void writeEffectParameterValue(JsonVariant valueJson, const EffectParameterValue& value)
{
    if (std::holds_alternative<int32_t>(value))
    {
        valueJson.set(std::get<int32_t>(value));
        return;
    }

    if (std::holds_alternative<float>(value))
    {
        valueJson.set(std::get<float>(value));
        return;
    }

    if (std::holds_alternative<bool>(value))
    {
        valueJson.set(std::get<bool>(value));
        return;
    }

    valueJson.set(std::get<std::string>(value).c_str());
}

[[nodiscard]] inline EffectParameterValue readEffectParameterValue(const JsonVariantConst valueJson,
                                                                   const EffectParameterValueType type)
{
    switch (type)
    {
        case EffectParameterValueType::Float:
            return EffectParameterValue{valueJson | 0.0F};
        case EffectParameterValueType::Boolean:
            return EffectParameterValue{valueJson | false};
        case EffectParameterValueType::Enum:
        case EffectParameterValueType::Color:
            return EffectParameterValue{std::string(valueJson | "")};
        case EffectParameterValueType::Integer:
        default:
            return EffectParameterValue{valueJson | int32_t{0}};
    }
}

inline void writeEffectNumericValue(JsonVariant valueJson, const EffectParameterNumericValue& value)
{
    if (std::holds_alternative<float>(value))
    {
        valueJson.set(std::get<float>(value));
        return;
    }

    valueJson.set(std::get<int32_t>(value));
}

[[nodiscard]] inline EffectParameterNumericValue readEffectNumericValue(const JsonVariantConst valueJson)
{
    if (valueJson.is<float>() || valueJson.is<double>())
    {
        return EffectParameterNumericValue{valueJson | 0.0F};
    }

    return EffectParameterNumericValue{valueJson | int32_t{0}};
}

} // namespace Detail

struct EffectParameterOption
{
    std::string id{};
    std::string displayName{};

    EffectParameterOption() = default;

    EffectParameterOption(std::string optionId, std::string optionDisplayName)
        : id(std::move(optionId)), displayName(std::move(optionDisplayName))
    {
    }

    [[nodiscard]] bool operator==(const EffectParameterOption& other) const = default;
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

    [[nodiscard]] bool operator==(const EffectParameterDescriptor& other) const = default;

    [[nodiscard]] bool isValid() const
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

struct EffectRegistration
{
    EffectId id{};
    std::string displayName{};
    std::string sourceModule{};
    std::string description{};
    std::string tags{};
    EffectStageKind stageKind = EffectStageKind::Source;
    std::vector<EffectParameterDescriptor> parameters{};
    EffectInstanceFactory factory{};

    [[nodiscard]] bool isValid() const
    {
        if (id.empty() || displayName.empty() || sourceModule.empty() || !static_cast<bool>(factory))
        {
            return false;
        }

        for (const EffectParameterDescriptor& parameter : parameters)
        {
            if (!parameter.isValid())
            {
                return false;
            }
        }

        return true;
    }

    [[nodiscard]] BaseEffectPtr createInstance() const
    {
        if (!factory)
        {
            return {};
        }

        return factory();
    }
};

struct EffectCatalogEntry
{
    std::string id{};
    std::string displayName{};
    std::string sourceModule{};
    std::string description{};
    std::string tags{};
    std::vector<EffectParameterDescriptor> parameters{};

    [[nodiscard]] bool operator==(const EffectCatalogEntry& other) const = default;
};

using EffectCatalogEntrySpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"sourceModule", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"description", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"tags", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"parameters", lumalink::json::spec::array_of<EffectParameterDescriptorSpec>>>;
using EffectCatalogSpec = lumalink::json::spec::array_of<EffectCatalogEntrySpec>;

} // namespace lumalink::render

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
} // namespace lumalink::render

template <> struct lumalink::json::traits::object_fields<lumalink::render::EffectCatalogEntry>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::EffectCatalogEntry::id, &lumalink::render::EffectCatalogEntry::displayName,
        &lumalink::render::EffectCatalogEntry::sourceModule, &lumalink::render::EffectCatalogEntry::description,
        &lumalink::render::EffectCatalogEntry::tags, &lumalink::render::EffectCatalogEntry::parameters);
};
