#pragma once

#include "kernel/EffectRegistration.h"
#include "util/Json.h"

namespace PicoLED::MsgBus
{

[[nodiscard]] inline Render::EffectParameterOption parseEffectParameterOption(const JsonObjectConst& json)
{
    Render::EffectParameterOption option;
    option.id = json["id"] | "";
    option.displayName = json["displayName"] | "";
    return option;
}

inline void serializeEffectParameterOption(JsonObject json, const Render::EffectParameterOption& option)
{
    json["id"] = option.id.c_str();
    json["displayName"] = option.displayName.c_str();
}

[[nodiscard]] inline Render::EffectParameterDescriptor parseEffectParameterDescriptor(const JsonObjectConst& json)
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = json["id"] | "";
    descriptor.displayName = json["displayName"] | "";
    descriptor.icon = json["icon"] | "";
    descriptor.valueType = Render::Detail::effectParameterValueTypeFromString(json["valueType"] | "integer");
    descriptor.controlType = Render::Detail::effectParameterControlTypeFromString(json["controlType"] | "auto");
    descriptor.initialValue = Render::Detail::readEffectParameterValue(json["initialValue"], descriptor.valueType);
    descriptor.minValue = Render::Detail::readEffectNumericValue(json["minValue"]);
    descriptor.maxValue = Render::Detail::readEffectNumericValue(json["maxValue"]);

    for (JsonVariantConst optionValue : json["options"].as<JsonArrayConst>())
    {
        descriptor.options.push_back(parseEffectParameterOption(optionValue.as<JsonObjectConst>()));
    }

    if (json["unit"].is<const char*>())
    {
        descriptor.unit = std::string(json["unit"] | "");
    }

    return descriptor;
}

inline void serializeEffectParameterDescriptor(JsonObject json, const Render::EffectParameterDescriptor& descriptor)
{
    json["id"] = descriptor.id.c_str();
    json["displayName"] = descriptor.displayName.c_str();
    json["icon"] = descriptor.icon.c_str();
    json["valueType"] = Render::Detail::effectParameterValueTypeName(descriptor.valueType);
    json["controlType"] = Render::Detail::effectParameterControlTypeName(descriptor.controlType);
    Render::Detail::writeEffectParameterValue(json["initialValue"], descriptor.initialValue);
    Render::Detail::writeEffectNumericValue(json["minValue"], descriptor.minValue);
    Render::Detail::writeEffectNumericValue(json["maxValue"], descriptor.maxValue);

    JsonArray optionsJson = json["options"].to<JsonArray>();
    for (const Render::EffectParameterOption& option : descriptor.options)
    {
        JsonObject optionJson = optionsJson.add<JsonObject>();
        serializeEffectParameterOption(optionJson, option);
    }

    if (descriptor.unit.has_value())
    {
        json["unit"] = descriptor.unit->c_str();
    }
}

} // namespace PicoLED::MsgBus