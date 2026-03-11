#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "util/Json.h"

namespace PicoLED
{

struct ModuleCatalogEntryReadModel
{
    std::string name;
    uint32_t rank = 100;
    bool enabled = true;
    bool critical = false;
    std::string status = "enabled";
    std::vector<std::string> commands;
    std::vector<std::string> queries;
    std::vector<std::string> endpoints;

    [[nodiscard]] static ModuleCatalogEntryReadModel fromJsonObject(const JsonObjectConst& json)
    {
        ModuleCatalogEntryReadModel model;
        model.name = json["name"] | "";
        model.rank = json["rank"] | 100;
        model.enabled = json["enabled"] | true;
        model.critical = json["critical"] | false;
        model.status = json["status"] | "enabled";

        for (JsonVariantConst command : json["commands"].as<JsonArrayConst>())
        {
            model.commands.push_back(command | "");
        }

        for (JsonVariantConst query : json["queries"].as<JsonArrayConst>())
        {
            model.queries.push_back(query | "");
        }

        for (JsonVariantConst endpoint : json["endpoints"].as<JsonArrayConst>())
        {
            model.endpoints.push_back(endpoint | "");
        }

        return model;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["name"] = name.c_str();
        json["rank"] = rank;
        json["enabled"] = enabled;
        json["critical"] = critical;
        json["status"] = status.c_str();

        JsonArray commandsJson = json["commands"].to<JsonArray>();
        for (const std::string& command : commands)
        {
            commandsJson.add(command.c_str());
        }

        JsonArray queriesJson = json["queries"].to<JsonArray>();
        for (const std::string& query : queries)
        {
            queriesJson.add(query.c_str());
        }

        JsonArray endpointsJson = json["endpoints"].to<JsonArray>();
        for (const std::string& endpoint : endpoints)
        {
            endpointsJson.add(endpoint.c_str());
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

struct ModuleCatalogReadModel
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","modules"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"modules":{"type":"array","items":{"type":"object"}}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<ModuleCatalogEntryReadModel> modules;

    [[nodiscard]] static ModuleCatalogReadModel fromJsonObject(const JsonObjectConst& json)
    {
        ModuleCatalogReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;

        for (JsonVariantConst moduleValue : json["modules"].as<JsonArrayConst>())
        {
            model.modules.push_back(ModuleCatalogEntryReadModel::fromJsonObject(moduleValue.as<JsonObjectConst>()));
        }

        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;

        JsonArray modulesJson = json["modules"].to<JsonArray>();
        for (const ModuleCatalogEntryReadModel& module : modules)
        {
            JsonObject moduleJson = modulesJson.add<JsonObject>();
            module.writeJsonObject(moduleJson);
        }

        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct GetModuleCatalogQuery
{
    static constexpr std::string_view TypeKey = "query.module.catalog";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static GetModuleCatalogQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetModuleCatalogQuery{};
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        return jsonDocument_.to<JsonObject>();
    }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace PicoLED