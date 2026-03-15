#pragma once

#include "control/contracts/effects/EffectControlContracts.h"
#include "util/Json.h"

namespace PicoLED
{

namespace PaletteControl::Detail
{

[[nodiscard]] inline JsonValidationResult invalidPayload(std::string message)
{
    return JsonValidationResult::failure("CTL_PAYLOAD_INVALID", std::move(message));
}

inline void writePaletteCatalogEntryJson(JsonObject& json, const PaletteCatalogEntryReadModel& model)
{
    json["id"] = model.id.c_str();
    json["displayName"] = model.displayName.c_str();

    JsonArray parametersJson = json["parameters"].to<JsonArray>();
    for (const Render::EffectParameterDescriptor& parameter : model.parameters)
    {
        JsonDocument parameterDocument = PicoLED::toJsonDocument(parameter);
        JsonObject parameterJson = parametersJson.add<JsonObject>();
        parameterJson.set(parameterDocument.as<JsonObjectConst>());
    }
}

} // namespace PaletteControl::Detail

template <> struct JsonContractTraits<PaletteControl::PaletteCatalogEntryReadModel>
{
    [[nodiscard]] static PaletteControl::PaletteCatalogEntryReadModel fromJsonObject(const JsonObjectConst& json)
    {
        PaletteControl::PaletteCatalogEntryReadModel model;
        model.id = json["id"] | "";
        model.displayName = json["displayName"] | "";

        for (JsonVariantConst parameterValue : json["parameters"].as<JsonArrayConst>())
        {
            model.parameters.push_back(
                PicoLED::fromJsonObject<Render::EffectParameterDescriptor>(parameterValue.as<JsonObjectConst>()));
        }

        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const PaletteControl::PaletteCatalogEntryReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        PaletteControl::Detail::writePaletteCatalogEntryJson(json, model);
        return document;
    }
};

template <> struct JsonContractTraits<PaletteControl::PaletteCatalogReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","palettes"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"palettes":{"type":"array","items":{"type":"object","required":["id","displayName","parameters"],"properties":{"id":{"type":"string"},"displayName":{"type":"string"},"parameters":{"type":"array","items":{"type":"object"}}}}}}})json";

    [[nodiscard]] static PaletteControl::PaletteCatalogReadModel fromJsonObject(const JsonObjectConst& json)
    {
        PaletteControl::PaletteCatalogReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;

        for (JsonVariantConst paletteValue : json["palettes"].as<JsonArrayConst>())
        {
            model.palettes.push_back(PicoLED::fromJsonObject<PaletteControl::PaletteCatalogEntryReadModel>(
                paletteValue.as<JsonObjectConst>()));
        }

        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const PaletteControl::PaletteCatalogReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = model.schemaVersion;
        json["stateVersion"] = model.stateVersion;

        JsonArray palettes = json["palettes"].to<JsonArray>();
        for (const PaletteControl::PaletteCatalogEntryReadModel& palette : model.palettes)
        {
            JsonDocument paletteDocument = PicoLED::toJsonDocument(palette);
            JsonObject paletteJson = palettes.add<JsonObject>();
            paletteJson.set(paletteDocument.as<JsonObjectConst>());
        }

        return document;
    }
};

template <> struct JsonContractTraits<PaletteControl::PaletteReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","palette"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"palette":{"type":"object","required":["id","displayName","parameters"],"properties":{"id":{"type":"string"},"displayName":{"type":"string"},"parameters":{"type":"array","items":{"type":"object"}}}}}})json";

    [[nodiscard]] static PaletteControl::PaletteReadModel fromJsonObject(const JsonObjectConst& json)
    {
        PaletteControl::PaletteReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.palette = PicoLED::fromJsonObject<PaletteControl::PaletteCatalogEntryReadModel>(
            json["palette"].as<JsonObjectConst>());
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const PaletteControl::PaletteReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = model.schemaVersion;
        json["stateVersion"] = model.stateVersion;

        JsonDocument paletteDocument = PicoLED::toJsonDocument(model.palette);
        JsonObject paletteJson = json["palette"].to<JsonObject>();
        paletteJson.set(paletteDocument.as<JsonObjectConst>());
        return document;
    }
};

template <> struct JsonContractTraits<PaletteControl::GetPaletteCatalogQuery>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return JsonValidationResult::success();
    }

    [[nodiscard]] static PaletteControl::GetPaletteCatalogQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return PaletteControl::GetPaletteCatalogQuery{};
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const PaletteControl::GetPaletteCatalogQuery& query)
    {
        (void)query;
        JsonDocument document;
        document.to<JsonObject>();
        return document;
    }
};

template <> struct JsonContractTraits<PaletteControl::GetPaletteQuery>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["paletteId"],"properties":{"paletteId":{"type":"string"}}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["paletteId"].is<const char*>())
        {
            return PaletteControl::Detail::invalidPayload("Field 'paletteId' must be a string");
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static PaletteControl::GetPaletteQuery fromJsonObject(const JsonObjectConst& json)
    {
        PaletteControl::GetPaletteQuery query;
        query.paletteId = json["paletteId"] | "";
        return query;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const PaletteControl::GetPaletteQuery& query)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["paletteId"] = query.paletteId.c_str();
        return document;
    }
};

} // namespace PicoLED