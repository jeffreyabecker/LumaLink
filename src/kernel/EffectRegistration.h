#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "render/BaseEffect.h"
#include "util/Json.h"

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

    [[nodiscard]] static EffectParameterOption fromJsonObject(const JsonObjectConst& json)
    {
        EffectParameterOption option;
        option.id = json["id"] | "";
        option.displayName = json["displayName"] | "";
        return option;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["id"] = id.c_str();
        json["displayName"] = displayName.c_str();
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        writeJsonObject(json);
        return json;
    }
    [[nodiscard]] bool operator==(const EffectParameterOption& other) const = default;

  private:
    mutable JsonDocument jsonDocument_;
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

    [[nodiscard]] static EffectParameterDescriptor fromJsonObject(const JsonObjectConst& json)
    {
        EffectParameterDescriptor descriptor;
        descriptor.id = json["id"] | "";
        descriptor.displayName = json["displayName"] | "";
        descriptor.icon = json["icon"] | "";
        descriptor.valueType = Detail::effectParameterValueTypeFromString(json["valueType"] | "integer");
        descriptor.controlType = Detail::effectParameterControlTypeFromString(json["controlType"] | "auto");
        descriptor.initialValue = Detail::readEffectParameterValue(json["initialValue"], descriptor.valueType);
        descriptor.minValue = Detail::readEffectNumericValue(json["minValue"]);
        descriptor.maxValue = Detail::readEffectNumericValue(json["maxValue"]);

        for (JsonVariantConst optionValue : json["options"].as<JsonArrayConst>())
        {
            descriptor.options.push_back(EffectParameterOption::fromJsonObject(optionValue.as<JsonObjectConst>()));
        }

        if (json["unit"].is<const char*>())
        {
            descriptor.unit = std::string(json["unit"] | "");
        }

        return descriptor;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["id"] = id.c_str();
        json["displayName"] = displayName.c_str();
        json["icon"] = icon.c_str();
        json["valueType"] = Detail::effectParameterValueTypeName(valueType);
        json["controlType"] = Detail::effectParameterControlTypeName(controlType);
        Detail::writeEffectParameterValue(json["initialValue"], initialValue);
        Detail::writeEffectNumericValue(json["minValue"], minValue);
        Detail::writeEffectNumericValue(json["maxValue"], maxValue);

        JsonArray optionsJson = json["options"].to<JsonArray>();
        for (const EffectParameterOption& option : options)
        {
            JsonObject optionJson = optionsJson.add<JsonObject>();
            option.writeJsonObject(optionJson);
        }

        if (unit.has_value())
        {
            json["unit"] = unit->c_str();
        }
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        writeJsonObject(json);
        return json;
    }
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

  private:
    mutable JsonDocument jsonDocument_;
};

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

} // namespace lumalink::render
