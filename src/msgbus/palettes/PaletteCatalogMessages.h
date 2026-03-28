#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "msgbus/EffectParameterJson.h"
#include "render/PaletteDefinitions.h"
#include "util/Json.h"

namespace PicoLED::MsgBus::Palettes
{

struct PaletteCatalogMessageEntry
{
    std::string id;
    std::string displayName;
    std::vector<Render::EffectParameterDescriptor> parameters;
};

struct PaletteCatalogSnapshot
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","palettes"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"palettes":{"type":"array","items":{"type":"object","required":["id","displayName","parameters"],"properties":{"id":{"type":"string"},"displayName":{"type":"string"},"parameters":{"type":"array","items":{"type":"object"}}}}}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<PaletteCatalogMessageEntry> palettes;
};

struct GetPaletteCatalogMessage
{
    static constexpr std::string_view MessageId = "palettes.catalog.get";

    using Result = PaletteCatalogSnapshot;
};

[[nodiscard]] inline JsonDocument serializePaletteCatalogMessageEntry(const PaletteCatalogMessageEntry& entry)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["id"] = entry.id.c_str();
    json["displayName"] = entry.displayName.c_str();

    JsonArray parametersJson = json["parameters"].to<JsonArray>();
    for (const Render::EffectParameterDescriptor& parameter : entry.parameters)
    {
        JsonObject parameterJson = parametersJson.add<JsonObject>();
        serializeEffectParameterDescriptor(parameterJson, parameter);
    }

    return document;
}

[[nodiscard]] inline JsonDocument serializePaletteCatalogSnapshot(const PaletteCatalogSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["stateVersion"] = snapshot.stateVersion;

    JsonArray palettesJson = json["palettes"].to<JsonArray>();
    for (const PaletteCatalogMessageEntry& palette : snapshot.palettes)
    {
        palettesJson.add(serializePaletteCatalogMessageEntry(palette).as<JsonObjectConst>());
    }

    return document;
}

} // namespace PicoLED::MsgBus::Palettes