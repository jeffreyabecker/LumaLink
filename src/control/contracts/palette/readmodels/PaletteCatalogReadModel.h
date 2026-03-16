#pragma once

#include <cstdint>
#include <vector>

#include "control/contracts/palette/readmodels/PaletteCatalogEntryReadModel.h"
#include "util/Json.h"

namespace PicoLED
{

namespace PaletteControl
{

struct PaletteCatalogReadModel
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","palettes"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"palettes":{"type":"array","items":{"type":"object","required":["id","displayName","parameters"],"properties":{"id":{"type":"string"},"displayName":{"type":"string"},"parameters":{"type":"array","items":{"type":"object"}}}}}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<PaletteCatalogEntryReadModel> palettes;

    [[nodiscard]] static PaletteCatalogReadModel fromJsonObject(const JsonObjectConst& json)
    {
        PaletteCatalogReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;

        for (JsonVariantConst paletteValue : json["palettes"].as<JsonArrayConst>())
        {
            model.palettes.push_back(PaletteCatalogEntryReadModel::fromJsonObject(paletteValue.as<JsonObjectConst>()));
        }

        return model;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;

        JsonArray palettesJson = json["palettes"].to<JsonArray>();
        for (const PaletteCatalogEntryReadModel& palette : palettes)
        {
            JsonObject paletteJson = palettesJson.add<JsonObject>();
            palette.writeJsonObject(paletteJson);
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

} // namespace PaletteControl

} // namespace PicoLED