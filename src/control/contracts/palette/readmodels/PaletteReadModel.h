#pragma once

#include <cstdint>

#include "control/contracts/palette/readmodels/PaletteCatalogEntryReadModel.h"
#include "util/Json.h"

namespace PicoLED
{

namespace PaletteControl
{

struct PaletteReadModel
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","palette"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"palette":{"type":"object","required":["id","displayName","parameters"],"properties":{"id":{"type":"string"},"displayName":{"type":"string"},"parameters":{"type":"array","items":{"type":"object"}}}}}})json";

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

    void writeJsonObject(JsonObject& json) const
    {
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;

        JsonObject paletteJson = json["palette"].to<JsonObject>();
        palette.writeJsonObject(paletteJson);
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