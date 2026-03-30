#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "kernel/EffectRegistration.h"
#include "msgbus/EffectParameterJson.h"
#include "util/Json.h"

namespace PicoLED::MsgBus::Effects
{

struct EffectCatalogEntry
{
    std::string id;
    std::string displayName;
    std::string sourceModule;
    std::string description;
    std::string tags;
    std::vector<Render::EffectParameterDescriptor> parameters;
};

struct EffectCatalogSnapshot
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","catalogVersion","effects"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"catalogVersion":{"type":"integer"},"effects":{"type":"array","items":{"type":"object","required":["id","displayName","sourceModule","description","tags","parameters"],"properties":{"id":{"type":"string"},"displayName":{"type":"string"},"sourceModule":{"type":"string"},"description":{"type":"string"},"tags":{"type":"string"},"parameters":{"type":"array","items":{"type":"object"}}}}}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t catalogVersion = 0;
    std::vector<EffectCatalogEntry> effects;
};

struct GetEffectCatalogMessage
{
    static constexpr std::string_view MessageId = "effects.catalog.get";

    using Result = EffectCatalogSnapshot;
};

[[nodiscard]] inline JsonDocument serializeEffectCatalogEntry(const EffectCatalogEntry& entry)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["id"] = entry.id.c_str();
    json["displayName"] = entry.displayName.c_str();
    json["sourceModule"] = entry.sourceModule.c_str();
    json["description"] = entry.description.c_str();
    json["tags"] = entry.tags.c_str();

    JsonArray parametersJson = json["parameters"].to<JsonArray>();
    for (const Render::EffectParameterDescriptor& parameter : entry.parameters)
    {
        JsonObject parameterJson = parametersJson.add<JsonObject>();
        serializeEffectParameterDescriptor(parameterJson, parameter);
    }

    return document;
}

[[nodiscard]] inline JsonDocument serializeEffectCatalogSnapshot(const EffectCatalogSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["stateVersion"] = snapshot.stateVersion;
    json["catalogVersion"] = snapshot.catalogVersion;

    JsonArray effectsJson = json["effects"].to<JsonArray>();
    for (const EffectCatalogEntry& effect : snapshot.effects)
    {
        effectsJson.add(serializeEffectCatalogEntry(effect).as<JsonObjectConst>());
    }

    return document;
}

} // namespace PicoLED::MsgBus::Effects