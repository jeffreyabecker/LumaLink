#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "util/Json.h"

namespace PicoLED
{

enum class ControlContractKind : uint8_t
{
    Command,
    Query,
    Event,
};

[[nodiscard]] inline const char* controlContractKindName(const ControlContractKind kind)
{
    switch (kind)
    {
        case ControlContractKind::Command:
            return "command";
        case ControlContractKind::Query:
            return "query";
        case ControlContractKind::Event:
            return "event";
    }

    return "command";
}

[[nodiscard]] inline ControlContractKind controlContractKindFromString(const std::string_view kind)
{
    if (kind == "query")
    {
        return ControlContractKind::Query;
    }

    if (kind == "event")
    {
        return ControlContractKind::Event;
    }

    return ControlContractKind::Command;
}

struct ControlContractDescriptor
{
    std::string id;
    ControlContractKind kind = ControlContractKind::Command;
    std::string provider;
    std::string requestSchema;
    std::string responseSchema;
    bool enabled = true;
    bool stateMutating = false;

    [[nodiscard]] static ControlContractDescriptor fromJsonObject(const JsonObjectConst& json)
    {
        ControlContractDescriptor descriptor;
        descriptor.id = json["id"] | "";
        descriptor.kind = controlContractKindFromString(json["kind"] | "command");
        descriptor.provider = json["provider"] | "";
        descriptor.requestSchema = json["requestSchema"] | "";
        descriptor.responseSchema = json["responseSchema"] | "";
        descriptor.enabled = json["enabled"] | true;
        descriptor.stateMutating = json["stateMutating"] | false;
        return descriptor;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["id"] = id.c_str();
        json["kind"] = controlContractKindName(kind);
        json["provider"] = provider.c_str();
        json["requestSchema"] = requestSchema.c_str();
        json["responseSchema"] = responseSchema.c_str();
        json["enabled"] = enabled;
        json["stateMutating"] = stateMutating;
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

struct GetControlCatalogQuery
{
    static constexpr std::string_view TypeKey = "query.control.catalog";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static GetControlCatalogQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetControlCatalogQuery{};
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        return jsonDocument_.to<JsonObject>();
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct ControlCatalogReadModel
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","catalogGeneration","contracts"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"catalogGeneration":{"type":"integer"},"contracts":{"type":"array","items":{"type":"object"}}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t catalogGeneration = 0;
    std::vector<ControlContractDescriptor> contracts;

    [[nodiscard]] static ControlCatalogReadModel fromJsonObject(const JsonObjectConst& json)
    {
        ControlCatalogReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.catalogGeneration = json["catalogGeneration"] | 0;

        for (JsonVariantConst contractValue : json["contracts"].as<JsonArrayConst>())
        {
            model.contracts.push_back(ControlContractDescriptor::fromJsonObject(contractValue.as<JsonObjectConst>()));
        }

        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        json["catalogGeneration"] = catalogGeneration;

        JsonArray contractsJson = json["contracts"].to<JsonArray>();
        for (const ControlContractDescriptor& descriptor : contracts)
        {
            JsonObject contractJson = contractsJson.add<JsonObject>();
            descriptor.writeJsonObject(contractJson);
        }

        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace PicoLED