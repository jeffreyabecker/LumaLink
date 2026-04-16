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
#include "IdSpec.h"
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


using EffectInstanceFactory = std::function<BaseEffectPtr()>;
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


    bool operator==(const EffectRegistration& other) const = default;

    bool isValid() const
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

    BaseEffectPtr createInstance() const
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

    bool operator==(const EffectCatalogEntry& other) const = default;
};

using EffectCatalogEntrySpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"id", IdSpec>,
    lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"sourceModule", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"description", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"tags", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"parameters", lumalink::json::spec::array_of<EffectParameterDescriptorSpec>>>;
using EffectCatalogSpec = lumalink::json::spec::array_of<EffectCatalogEntrySpec>;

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

template <> struct lumalink::json::traits::object_fields<lumalink::render::EffectCatalogEntry>
{
    static constexpr auto members = std::make_tuple(
        &lumalink::render::EffectCatalogEntry::id, &lumalink::render::EffectCatalogEntry::displayName,
        &lumalink::render::EffectCatalogEntry::sourceModule, &lumalink::render::EffectCatalogEntry::description,
        &lumalink::render::EffectCatalogEntry::tags, &lumalink::render::EffectCatalogEntry::parameters);
};

