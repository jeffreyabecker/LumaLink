#pragma once

#include "util/Json.h"

namespace PicoLED
{

namespace PaletteControl::Detail
{

[[nodiscard]] inline JsonValidationResult invalidPayload(std::string message)
{
    return JsonValidationResult::failure("CTL_PAYLOAD_INVALID", std::move(message));
}

[[nodiscard]] inline const char* paletteIssueMessage(const PaletteConfigIssueCode code)
{
    switch (code)
    {
        case PaletteConfigIssueCode::MissingId:
            return "Field 'palette.id' is required";
        case PaletteConfigIssueCode::InvalidId:
            return "Field 'palette.id' must use lowercase letters, digits, and single dashes";
        case PaletteConfigIssueCode::DuplicateId:
            return "Field 'palette.id' must be unique";
        case PaletteConfigIssueCode::MissingDisplayName:
            return "Field 'palette.displayName' is required";
        case PaletteConfigIssueCode::InvalidSortOrder:
            return "Field 'palette.sortOrder' must be finite";
        case PaletteConfigIssueCode::MissingSource:
            return "Field 'palette.source' is required";
        case PaletteConfigIssueCode::ConflictingSourceShape:
            return "Field 'palette.source' must define either stops or generator fields, not both";
        case PaletteConfigIssueCode::MissingStops:
            return "Field 'palette.source.stops' is required for stop palettes";
        case PaletteConfigIssueCode::InvalidStops:
            return "Field 'palette.source.stops' must contain a valid stops specification";
        case PaletteConfigIssueCode::MissingGeneratorId:
            return "Field 'palette.source.generatorId' is required for generator palettes";
        case PaletteConfigIssueCode::MissingGeneratorParams:
            return "Field 'palette.source.params' is required for generator palettes";
        case PaletteConfigIssueCode::InvalidGeneratorParams:
            return "Field 'palette.source.params' must be a JSON object";
    }

    return "Palette payload is invalid";
}

[[nodiscard]] inline JsonValidationResult validatePaletteDefinitionPayload(const JsonObjectConst& json)
{
    PaletteCatalogConfig catalog;
    catalog.palettes.push_back(PaletteDefinitionConfig::fromJsonObject(json));

    const std::vector<PaletteConfigIssue> issues = catalog.validate();
    if (issues.empty())
    {
        return JsonValidationResult::success();
    }

    return invalidPayload(paletteIssueMessage(issues.front().code));
}

inline void writePaletteCatalogEntryJson(JsonObject& json, const PaletteCatalogEntryReadModel& model)
{
    json["id"] = model.id.c_str();
    json["displayName"] = model.displayName.c_str();
    json["sortOrder"] = model.sortOrder;
    json["sourceKind"] = model.sourceKind.c_str();
    if (!model.stops.empty())
    {
        json["stops"] = model.stops.c_str();
    }
    if (!model.generatorId.empty())
    {
        json["generatorId"] = model.generatorId.c_str();
    }
    if (!model.params.empty())
    {
        JsonObject paramsJson = json["params"].to<JsonObject>();
        PicoLED::Detail::writePaletteParamsJson(paramsJson, model.params);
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
        model.sortOrder = json["sortOrder"] | 0.0;
        model.sourceKind = json["sourceKind"] | "stops";
        model.stops = json["stops"] | "";
        model.generatorId = json["generatorId"] | "";
        if (json["params"].is<JsonObjectConst>())
        {
            model.params = PicoLED::Detail::readPaletteParamsMap(json["params"].as<JsonObjectConst>());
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

template <> struct JsonContractTraits<PaletteControl::PaletteGeneratorParameterReadModel>
{
    [[nodiscard]] static PaletteControl::PaletteGeneratorParameterReadModel fromJsonObject(const JsonObjectConst& json)
    {
        PaletteControl::PaletteGeneratorParameterReadModel model;
        model.key = json["key"] | "";
        model.valueType = json["valueType"] | "";
        model.required = json["required"] | false;
        model.defaultValue = json["defaultValue"] | "";
        model.minimumValue = json["minimumValue"] | "";
        model.maximumValue = json["maximumValue"] | "";
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const PaletteControl::PaletteGeneratorParameterReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["key"] = model.key.c_str();
        json["valueType"] = model.valueType.c_str();
        json["required"] = model.required;
        json["defaultValue"] = model.defaultValue.c_str();
        json["minimumValue"] = model.minimumValue.c_str();
        json["maximumValue"] = model.maximumValue.c_str();
        return document;
    }
};

template <> struct JsonContractTraits<PaletteControl::PaletteGeneratorDescriptorReadModel>
{
    [[nodiscard]] static PaletteControl::PaletteGeneratorDescriptorReadModel fromJsonObject(const JsonObjectConst& json)
    {
        PaletteControl::PaletteGeneratorDescriptorReadModel model;
        model.id = json["id"] | "";
        model.displayName = json["displayName"] | "";

        for (JsonVariantConst parameterValue : json["parameters"].as<JsonArrayConst>())
        {
            model.parameters.push_back(PicoLED::fromJsonObject<PaletteControl::PaletteGeneratorParameterReadModel>(
                parameterValue.as<JsonObjectConst>()));
        }

        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const PaletteControl::PaletteGeneratorDescriptorReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["id"] = model.id.c_str();
        json["displayName"] = model.displayName.c_str();

        JsonArray parameters = json["parameters"].to<JsonArray>();
        for (const PaletteControl::PaletteGeneratorParameterReadModel& parameter : model.parameters)
        {
            JsonDocument parameterDocument = PicoLED::toJsonDocument(parameter);
            JsonObject parameterJson = parameters.add<JsonObject>();
            parameterJson.set(parameterDocument.as<JsonObjectConst>());
        }

        return document;
    }
};

template <> struct JsonContractTraits<PaletteControl::PaletteCatalogReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","fallbackPaletteId","supportedGeneratorIds","generators","palettes"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"fallbackPaletteId":{"type":"string"},"supportedGeneratorIds":{"type":"array","items":{"type":"string"}},"generators":{"type":"array","items":{"type":"object"}},"palettes":{"type":"array","items":{"type":"object"}}}})json";

    [[nodiscard]] static PaletteControl::PaletteCatalogReadModel fromJsonObject(const JsonObjectConst& json)
    {
        PaletteControl::PaletteCatalogReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.fallbackPaletteId = json["fallbackPaletteId"] | "";

        for (JsonVariantConst generatorId : json["supportedGeneratorIds"].as<JsonArrayConst>())
        {
            model.supportedGeneratorIds.push_back(generatorId | "");
        }

        for (JsonVariantConst generatorValue : json["generators"].as<JsonArrayConst>())
        {
            model.generators.push_back(PicoLED::fromJsonObject<PaletteControl::PaletteGeneratorDescriptorReadModel>(
                generatorValue.as<JsonObjectConst>()));
        }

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
        json["fallbackPaletteId"] = model.fallbackPaletteId.c_str();

        JsonArray generatorIds = json["supportedGeneratorIds"].to<JsonArray>();
        for (const std::string& generatorId : model.supportedGeneratorIds)
        {
            generatorIds.add(generatorId.c_str());
        }

        JsonArray generators = json["generators"].to<JsonArray>();
        for (const PaletteControl::PaletteGeneratorDescriptorReadModel& generator : model.generators)
        {
            JsonDocument generatorDocument = PicoLED::toJsonDocument(generator);
            JsonObject generatorJson = generators.add<JsonObject>();
            generatorJson.set(generatorDocument.as<JsonObjectConst>());
        }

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
        R"json({"type":"object","required":["schemaVersion","stateVersion","palette"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"palette":{"type":"object"}}})json";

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

template <> struct JsonContractTraits<PaletteControl::UpsertPaletteCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["palette"],"properties":{"palette":{"type":"object"}}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["palette"].is<JsonObjectConst>())
        {
            return PaletteControl::Detail::invalidPayload("Field 'palette' must be a JSON object");
        }

        return PaletteControl::Detail::validatePaletteDefinitionPayload(json["palette"].as<JsonObjectConst>());
    }

    [[nodiscard]] static PaletteControl::UpsertPaletteCommand fromJsonObject(const JsonObjectConst& json)
    {
        PaletteControl::UpsertPaletteCommand command;
        command.palette = PaletteDefinitionConfig::fromJsonObject(json["palette"].as<JsonObjectConst>());
        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const PaletteControl::UpsertPaletteCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        JsonObject paletteJson = json["palette"].to<JsonObject>();
        command.palette.writeJsonObject(paletteJson);
        return document;
    }
};

template <> struct JsonContractTraits<PaletteControl::RemovePaletteCommand>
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

    [[nodiscard]] static PaletteControl::RemovePaletteCommand fromJsonObject(const JsonObjectConst& json)
    {
        PaletteControl::RemovePaletteCommand command;
        command.paletteId = json["paletteId"] | "";
        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const PaletteControl::RemovePaletteCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["paletteId"] = command.paletteId.c_str();
        return document;
    }
};

template <> struct JsonContractTraits<PaletteControl::ReorderPalettesCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["orderedIds"],"properties":{"orderedIds":{"type":"array","items":{"type":"string"}}}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        if (!json["orderedIds"].is<JsonArrayConst>())
        {
            return PaletteControl::Detail::invalidPayload("Field 'orderedIds' must be an array of strings");
        }

        for (JsonVariantConst paletteId : json["orderedIds"].as<JsonArrayConst>())
        {
            if (!paletteId.is<const char*>())
            {
                return PaletteControl::Detail::invalidPayload("Field 'orderedIds' must be an array of strings");
            }
        }

        return JsonValidationResult::success();
    }

    [[nodiscard]] static PaletteControl::ReorderPalettesCommand fromJsonObject(const JsonObjectConst& json)
    {
        PaletteControl::ReorderPalettesCommand command;
        for (JsonVariantConst paletteId : json["orderedIds"].as<JsonArrayConst>())
        {
            command.orderedIds.push_back(paletteId | "");
        }
        return command;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const PaletteControl::ReorderPalettesCommand& command)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        JsonArray orderedIds = json["orderedIds"].to<JsonArray>();
        for (const std::string& paletteId : command.orderedIds)
        {
            orderedIds.add(paletteId.c_str());
        }
        return document;
    }
};

} // namespace PicoLED