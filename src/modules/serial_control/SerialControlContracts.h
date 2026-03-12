#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "util/Json.h"

namespace PicoLED
{

namespace SerialControl
{

struct SerialControlStatusReadModel
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","healthy","adapterId","boundInterface","moduleStatus"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"healthy":{"type":"boolean"},"adapterId":{"type":"string"},"boundInterface":{"type":"string"},"moduleStatus":{"type":"string"}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 1;
    bool healthy = true;
    std::string adapterId = "serial";
    std::string boundInterface = "Serial";
    std::string moduleStatus = "healthy";

    [[nodiscard]] static SerialControlStatusReadModel fromJsonObject(const JsonObjectConst& json)
    {
        SerialControlStatusReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 1;
        model.healthy = json["healthy"] | true;
        model.adapterId = json["adapterId"] | "serial";
        model.boundInterface = json["boundInterface"] | "Serial";
        model.moduleStatus = json["moduleStatus"] | "healthy";
        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        json["healthy"] = healthy;
        json["adapterId"] = adapterId.c_str();
        json["boundInterface"] = boundInterface.c_str();
        json["moduleStatus"] = moduleStatus.c_str();
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct GetSerialControlStatusQuery
{
    static constexpr std::string_view TypeKey = "query.serial.control.status";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static GetSerialControlStatusQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetSerialControlStatusQuery{};
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        return jsonDocument_.to<JsonObject>();
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct SerialControlDiscoveryReadModel
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","protocolVersion","healthy","adapterId","moduleName","boundInterface","transport","moduleStatus","controlCatalogGeneration","moduleCatalogGeneration","capabilities","commands","queries"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"protocolVersion":{"type":"integer"},"healthy":{"type":"boolean"},"adapterId":{"type":"string"},"moduleName":{"type":"string"},"boundInterface":{"type":"string"},"transport":{"type":"string"},"moduleStatus":{"type":"string"},"controlCatalogGeneration":{"type":"integer"},"moduleCatalogGeneration":{"type":"integer"},"capabilities":{"type":"array","items":{"type":"string"}},"commands":{"type":"array","items":{"type":"string"}},"queries":{"type":"array","items":{"type":"string"}}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t protocolVersion = 1;
    bool healthy = true;
    std::string adapterId = "serial";
    std::string moduleName = "serial.control";
    std::string boundInterface = "Serial";
    std::string transport = "arduino.serial";
    std::string moduleStatus = "healthy";
    uint32_t controlCatalogGeneration = 0;
    uint32_t moduleCatalogGeneration = 0;
    std::vector<std::string> capabilities;
    std::vector<std::string> commands;
    std::vector<std::string> queries;

    [[nodiscard]] static SerialControlDiscoveryReadModel fromJsonObject(const JsonObjectConst& json)
    {
        SerialControlDiscoveryReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.protocolVersion = json["protocolVersion"] | 1;
        model.healthy = json["healthy"] | true;
        model.adapterId = json["adapterId"] | "serial";
        model.moduleName = json["moduleName"] | "serial.control";
        model.boundInterface = json["boundInterface"] | "Serial";
        model.transport = json["transport"] | "arduino.serial";
        model.moduleStatus = json["moduleStatus"] | "healthy";
        model.controlCatalogGeneration = json["controlCatalogGeneration"] | 0;
        model.moduleCatalogGeneration = json["moduleCatalogGeneration"] | 0;

        for (JsonVariantConst capability : json["capabilities"].as<JsonArrayConst>())
        {
            model.capabilities.push_back(capability | "");
        }

        for (JsonVariantConst command : json["commands"].as<JsonArrayConst>())
        {
            model.commands.push_back(command | "");
        }

        for (JsonVariantConst query : json["queries"].as<JsonArrayConst>())
        {
            model.queries.push_back(query | "");
        }

        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        json["protocolVersion"] = protocolVersion;
        json["healthy"] = healthy;
        json["adapterId"] = adapterId.c_str();
        json["moduleName"] = moduleName.c_str();
        json["boundInterface"] = boundInterface.c_str();
        json["transport"] = transport.c_str();
        json["moduleStatus"] = moduleStatus.c_str();
        json["controlCatalogGeneration"] = controlCatalogGeneration;
        json["moduleCatalogGeneration"] = moduleCatalogGeneration;

        JsonArray capabilitiesJson = json["capabilities"].to<JsonArray>();
        for (const std::string& capability : capabilities)
        {
            capabilitiesJson.add(capability.c_str());
        }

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

        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct GetSerialControlDiscoveryQuery
{
    static constexpr std::string_view TypeKey = "query.serial.control.discovery";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static GetSerialControlDiscoveryQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetSerialControlDiscoveryQuery{};
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        return jsonDocument_.to<JsonObject>();
    }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace SerialControl

} // namespace PicoLED