#pragma once

#include "util/Json.h"

namespace PicoLED
{

namespace EffectControl::Detail
{

inline void writeEffectParameterValue(JsonVariant valueJson, const Render::EffectParameterValue& value)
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

[[nodiscard]] inline Render::EffectParameterValue readEffectParameterValue(const JsonVariantConst valueJson,
                                                                           const Render::EffectParameterValueType type)
{
    switch (type)
    {
        case Render::EffectParameterValueType::Float:
            return Render::EffectParameterValue{valueJson | 0.0F};
        case Render::EffectParameterValueType::Boolean:
            return Render::EffectParameterValue{valueJson | false};
        case Render::EffectParameterValueType::Enum:
        case Render::EffectParameterValueType::Color:
            return Render::EffectParameterValue{std::string(valueJson | "")};
        case Render::EffectParameterValueType::Integer:
        default:
            return Render::EffectParameterValue{valueJson | int32_t{0}};
    }
}

inline void writeEffectNumericValue(JsonVariant valueJson, const Render::EffectParameterNumericValue& value)
{
    if (std::holds_alternative<float>(value))
    {
        valueJson.set(std::get<float>(value));
        return;
    }

    valueJson.set(std::get<int32_t>(value));
}

[[nodiscard]] inline Render::EffectParameterNumericValue readEffectNumericValue(const JsonVariantConst valueJson)
{
    if (valueJson.is<float>() || valueJson.is<double>())
    {
        return Render::EffectParameterNumericValue{valueJson | 0.0F};
    }

    return Render::EffectParameterNumericValue{valueJson | int32_t{0}};
}

} // namespace EffectControl::Detail

template <> struct JsonContractTraits<Render::EffectParameterOption>
{
    [[nodiscard]] static Render::EffectParameterOption fromJsonObject(const JsonObjectConst& json)
    {
        Render::EffectParameterOption option;
        option.id = json["id"] | "";
        option.displayName = json["displayName"] | "";
        return option;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const Render::EffectParameterOption& option)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["id"] = option.id.c_str();
        json["displayName"] = option.displayName.c_str();
        return document;
    }
};

template <> struct JsonContractTraits<Render::EffectParameterDescriptor>
{
    [[nodiscard]] static Render::EffectParameterDescriptor fromJsonObject(const JsonObjectConst& json)
    {
        Render::EffectParameterDescriptor descriptor;
        descriptor.id = json["id"] | "";
        descriptor.displayName = json["displayName"] | "";
        descriptor.icon = json["icon"] | "";
        descriptor.valueType = EffectControl::effectParameterValueTypeFromString(json["valueType"] | "integer");
        descriptor.controlType = EffectControl::effectParameterControlTypeFromString(json["controlType"] | "auto");
        descriptor.initialValue =
            EffectControl::Detail::readEffectParameterValue(json["initialValue"], descriptor.valueType);
        descriptor.minValue = EffectControl::Detail::readEffectNumericValue(json["minValue"]);
        descriptor.maxValue = EffectControl::Detail::readEffectNumericValue(json["maxValue"]);

        for (JsonVariantConst optionValue : json["options"].as<JsonArrayConst>())
        {
            descriptor.options.push_back(
                PicoLED::fromJsonObject<Render::EffectParameterOption>(optionValue.as<JsonObjectConst>()));
        }

        if (json["unit"].is<const char*>())
        {
            descriptor.unit = std::string(json["unit"] | "");
        }

        return descriptor;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const Render::EffectParameterDescriptor& descriptor)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["id"] = descriptor.id.c_str();
        json["displayName"] = descriptor.displayName.c_str();
        json["icon"] = descriptor.icon.c_str();
        json["valueType"] = EffectControl::effectParameterValueTypeName(descriptor.valueType);
        json["controlType"] = EffectControl::effectParameterControlTypeName(descriptor.controlType);
        EffectControl::Detail::writeEffectParameterValue(json["initialValue"], descriptor.initialValue);
        EffectControl::Detail::writeEffectNumericValue(json["minValue"], descriptor.minValue);
        EffectControl::Detail::writeEffectNumericValue(json["maxValue"], descriptor.maxValue);

        JsonArray optionsJson = json["options"].to<JsonArray>();
        for (const Render::EffectParameterOption& option : descriptor.options)
        {
            JsonDocument optionDocument = PicoLED::toJsonDocument(option);
            JsonObject optionJson = optionsJson.add<JsonObject>();
            optionJson.set(optionDocument.as<JsonObjectConst>());
        }

        if (descriptor.unit.has_value())
        {
            json["unit"] = descriptor.unit->c_str();
        }

        return document;
    }
};

template <> struct JsonContractTraits<Render::EffectPaletteDescriptor>
{
    [[nodiscard]] static Render::EffectPaletteDescriptor fromJsonObject(const JsonObjectConst& json)
    {
        Render::EffectPaletteDescriptor descriptor;
        descriptor.required = json["required"] | true;
        descriptor.applicationMode =
            EffectControl::effectPaletteApplicationModeFromString(json["applicationMode"] | "sample-only");
        descriptor.allowsPaletteSelection = json["allowsPaletteSelection"] | true;
        return descriptor;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const Render::EffectPaletteDescriptor& descriptor)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["required"] = descriptor.required;
        json["applicationMode"] = EffectControl::effectPaletteApplicationModeName(descriptor.applicationMode);
        json["allowsPaletteSelection"] = descriptor.allowsPaletteSelection;
        return document;
    }
};

template <> struct JsonContractTraits<EffectControl::EffectCatalogEntryReadModel>
{
    [[nodiscard]] static EffectControl::EffectCatalogEntryReadModel fromJsonObject(const JsonObjectConst& json)
    {
        EffectControl::EffectCatalogEntryReadModel model;
        model.id = json["id"] | "";
        model.displayName = json["displayName"] | "";
        model.sourceModule = json["sourceModule"] | "";
        model.description = json["description"] | "";
        model.tags = json["tags"] | "";
        model.palette = PicoLED::fromJsonObject<Render::EffectPaletteDescriptor>(json["palette"].as<JsonObjectConst>());

        for (JsonVariantConst parameterValue : json["parameters"].as<JsonArrayConst>())
        {
            model.parameters.push_back(
                PicoLED::fromJsonObject<Render::EffectParameterDescriptor>(parameterValue.as<JsonObjectConst>()));
        }

        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const EffectControl::EffectCatalogEntryReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["id"] = model.id.c_str();
        json["displayName"] = model.displayName.c_str();
        json["sourceModule"] = model.sourceModule.c_str();
        json["description"] = model.description.c_str();
        json["tags"] = model.tags.c_str();

        JsonDocument paletteDocument = PicoLED::toJsonDocument(model.palette);
        JsonObject paletteJson = json["palette"].to<JsonObject>();
        paletteJson.set(paletteDocument.as<JsonObjectConst>());

        JsonArray parametersJson = json["parameters"].to<JsonArray>();
        for (const Render::EffectParameterDescriptor& parameter : model.parameters)
        {
            JsonDocument parameterDocument = PicoLED::toJsonDocument(parameter);
            JsonObject parameterJson = parametersJson.add<JsonObject>();
            parameterJson.set(parameterDocument.as<JsonObjectConst>());
        }

        return document;
    }
};

template <> struct JsonContractTraits<EffectControl::EffectCatalogReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","catalogVersion","effects"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"catalogVersion":{"type":"integer"},"effects":{"type":"array","items":{"type":"object"}}}})json";

    [[nodiscard]] static EffectControl::EffectCatalogReadModel fromJsonObject(const JsonObjectConst& json)
    {
        EffectControl::EffectCatalogReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.catalogVersion = json["catalogVersion"] | 0;

        for (JsonVariantConst effectValue : json["effects"].as<JsonArrayConst>())
        {
            model.effects.push_back(
                PicoLED::fromJsonObject<EffectControl::EffectCatalogEntryReadModel>(effectValue.as<JsonObjectConst>()));
        }

        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const EffectControl::EffectCatalogReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = model.schemaVersion;
        json["stateVersion"] = model.stateVersion;
        json["catalogVersion"] = model.catalogVersion;

        JsonArray effectsJson = json["effects"].to<JsonArray>();
        for (const EffectControl::EffectCatalogEntryReadModel& effect : model.effects)
        {
            JsonDocument effectDocument = PicoLED::toJsonDocument(effect);
            JsonObject effectJson = effectsJson.add<JsonObject>();
            effectJson.set(effectDocument.as<JsonObjectConst>());
        }

        return document;
    }
};

template <> struct JsonContractTraits<EffectControl::GetEffectCatalogQuery>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return JsonValidationResult::success();
    }

    [[nodiscard]] static EffectControl::GetEffectCatalogQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return EffectControl::GetEffectCatalogQuery{};
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const EffectControl::GetEffectCatalogQuery& query)
    {
        (void)query;
        JsonDocument document;
        document.to<JsonObject>();
        return document;
    }
};

} // namespace PicoLED