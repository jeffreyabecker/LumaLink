#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "config/PaletteConfig.h"
#include "util/Json.h"

namespace PicoLED
{

namespace PaletteControl
{

[[nodiscard]] inline const char* paletteSourceKindName(const PaletteSourceKind kind)
{
    switch (kind)
    {
        case PaletteSourceKind::Stops:
            return "stops";
        case PaletteSourceKind::Generator:
            return "generator";
    }

    return "stops";
}

[[nodiscard]] inline PaletteSourceKind paletteSourceKindFromString(const std::string_view kind)
{
    if (kind == "generator")
    {
        return PaletteSourceKind::Generator;
    }

    return PaletteSourceKind::Stops;
}

struct PaletteCatalogEntryReadModel
{
    std::string id;
    std::string displayName;
    double sortOrder = 0.0;
    std::string sourceKind = "stops";
    std::string stops;
    std::string generatorId;
    std::string paramsJson = "{}";

    [[nodiscard]] static PaletteCatalogEntryReadModel fromJsonObject(const JsonObjectConst& json)
    {
        PaletteCatalogEntryReadModel model;
        model.id = json["id"] | "";
        model.displayName = json["displayName"] | "";
        model.sortOrder = json["sortOrder"] | 0.0;
        model.sourceKind = json["sourceKind"] | "stops";
        model.stops = json["stops"] | "";
        model.generatorId = json["generatorId"] | "";
        model.paramsJson = json["paramsJson"] | "{}";
        return model;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["id"] = id.c_str();
        json["displayName"] = displayName.c_str();
        json["sortOrder"] = sortOrder;
        json["sourceKind"] = sourceKind.c_str();
        if (!stops.empty())
        {
            json["stops"] = stops.c_str();
        }
        if (!generatorId.empty())
        {
            json["generatorId"] = generatorId.c_str();
        }
        if (!paramsJson.empty())
        {
            json["paramsJson"] = paramsJson.c_str();
        }
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        writeJsonObject(json);
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct PaletteCatalogReadModel
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","fallbackPaletteId","supportedGeneratorIds","palettes"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"fallbackPaletteId":{"type":"string"},"supportedGeneratorIds":{"type":"array","items":{"type":"string"}},"palettes":{"type":"array","items":{"type":"object"}}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::string fallbackPaletteId;
    std::vector<std::string> supportedGeneratorIds;
    std::vector<PaletteCatalogEntryReadModel> palettes;

    [[nodiscard]] static PaletteCatalogReadModel fromJsonObject(const JsonObjectConst& json)
    {
        PaletteCatalogReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.fallbackPaletteId = json["fallbackPaletteId"] | "";

        JsonArrayConst generatorIds = json["supportedGeneratorIds"].as<JsonArrayConst>();
        for (JsonVariantConst generatorId : generatorIds)
        {
            model.supportedGeneratorIds.push_back(generatorId | "");
        }

        JsonArrayConst palettesJson = json["palettes"].as<JsonArrayConst>();
        for (JsonVariantConst paletteValue : palettesJson)
        {
            model.palettes.push_back(PaletteCatalogEntryReadModel::fromJsonObject(paletteValue.as<JsonObjectConst>()));
        }

        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        json["fallbackPaletteId"] = fallbackPaletteId.c_str();

        JsonArray generatorIds = json["supportedGeneratorIds"].to<JsonArray>();
        for (const std::string& generatorId : supportedGeneratorIds)
        {
            generatorIds.add(generatorId.c_str());
        }

        JsonArray palettesJson = json["palettes"].to<JsonArray>();
        for (const PaletteCatalogEntryReadModel& palette : palettes)
        {
            JsonObject paletteJson = palettesJson.add<JsonObject>();
            palette.writeJsonObject(paletteJson);
        }

        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct PaletteReadModel
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","palette"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"palette":{"type":"object"}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    PaletteCatalogEntryReadModel palette;

    [[nodiscard]] static PaletteReadModel fromJsonObject(const JsonObjectConst& json)
    {
        PaletteReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.palette = PaletteCatalogEntryReadModel::fromJsonObject(json["palette"].as<JsonObjectConst>());
        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        JsonObject paletteJson = json["palette"].to<JsonObject>();
        palette.writeJsonObject(paletteJson);
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct GetPaletteCatalogQuery
{
    static constexpr std::string_view TypeKey = "query.palette.catalog";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static GetPaletteCatalogQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetPaletteCatalogQuery{};
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        return jsonDocument_.to<JsonObject>();
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct GetPaletteQuery
{
    static constexpr std::string_view TypeKey = "query.palette.get";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["paletteId"],"properties":{"paletteId":{"type":"string"}}})json";

    std::string paletteId;

    [[nodiscard]] static GetPaletteQuery fromJsonObject(const JsonObjectConst& json)
    {
        GetPaletteQuery query;
        query.paletteId = json["paletteId"] | "";
        return query;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["paletteId"] = paletteId.c_str();
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct UpsertPaletteCommand
{
    static constexpr std::string_view TypeKey = "command.palette.upsert";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["palette"],"properties":{"palette":{"type":"object"}}})json";

    PaletteDefinitionConfig palette;

    [[nodiscard]] static UpsertPaletteCommand fromJsonObject(const JsonObjectConst& json)
    {
        UpsertPaletteCommand command;
        command.palette = PaletteDefinitionConfig::fromJsonObject(json["palette"].as<JsonObjectConst>());
        return command;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        JsonObject paletteJson = json["palette"].to<JsonObject>();
        palette.writeJsonObject(paletteJson);
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct RemovePaletteCommand
{
    static constexpr std::string_view TypeKey = "command.palette.remove";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["paletteId"],"properties":{"paletteId":{"type":"string"}}})json";

    std::string paletteId;

    [[nodiscard]] static RemovePaletteCommand fromJsonObject(const JsonObjectConst& json)
    {
        RemovePaletteCommand command;
        command.paletteId = json["paletteId"] | "";
        return command;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["paletteId"] = paletteId.c_str();
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct ReorderPalettesCommand
{
    static constexpr std::string_view TypeKey = "command.palette.reorder";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["orderedIds"],"properties":{"orderedIds":{"type":"array","items":{"type":"string"}}}})json";

    std::vector<std::string> orderedIds;

    [[nodiscard]] static ReorderPalettesCommand fromJsonObject(const JsonObjectConst& json)
    {
        ReorderPalettesCommand command;
        JsonArrayConst orderedIdsJson = json["orderedIds"].as<JsonArrayConst>();
        for (JsonVariantConst paletteId : orderedIdsJson)
        {
            command.orderedIds.push_back(paletteId | "");
        }
        return command;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        JsonArray orderedIdsJson = json["orderedIds"].to<JsonArray>();
        for (const std::string& paletteId : orderedIds)
        {
            orderedIdsJson.add(paletteId.c_str());
        }
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace PaletteControl

} // namespace PicoLED