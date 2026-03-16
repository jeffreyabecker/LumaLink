#pragma once

#include "control/contracts/ControlJsonCodecSupport.h"
#include "control/contracts/effects/EffectControlContracts.h"
#include "util/Json.h"

namespace PicoLED
{

namespace PaletteControl::Detail
{

inline void writePaletteCatalogEntryJson(JsonObject& json, const PaletteCatalogEntryReadModel& model)
{
    json["id"] = model.id.c_str();
    json["displayName"] = model.displayName.c_str();
    ControlJsonCodecSupport::writeObjectArray(json, "parameters", model.parameters);
}

} // namespace PaletteControl::Detail

template <> struct JsonContractTraits<PaletteControl::PaletteCatalogEntryReadModel>
{
    [[nodiscard]] static PaletteControl::PaletteCatalogEntryReadModel fromJsonObject(const JsonObjectConst& json)
    {
        PaletteControl::PaletteCatalogEntryReadModel model;
        model.id = json["id"] | "";
        model.displayName = json["displayName"] | "";
        model.parameters = ControlJsonCodecSupport::parseObjectArray<Render::EffectParameterDescriptor>(json,
                                                                                                         "parameters");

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
        model.palettes =
            ControlJsonCodecSupport::parseObjectArray<PaletteControl::PaletteCatalogEntryReadModel>(json, "palettes");

        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const PaletteControl::PaletteCatalogReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = model.schemaVersion;
        json["stateVersion"] = model.stateVersion;
        ControlJsonCodecSupport::writeObjectArray(json, "palettes", model.palettes);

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
        model.palette =
            ControlJsonCodecSupport::parseWrappedObject<PaletteControl::PaletteCatalogEntryReadModel>(json, "palette");
        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const PaletteControl::PaletteReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = model.schemaVersion;
        json["stateVersion"] = model.stateVersion;
        ControlJsonCodecSupport::writeWrappedObject(json, "palette", model.palette);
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
        return ControlJsonCodecSupport::parseEmptyQuery<PaletteControl::GetPaletteCatalogQuery>(json);
    }
};

template <> struct JsonContractTraits<PaletteControl::GetPaletteQuery>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["paletteId"],"properties":{"paletteId":{"type":"string"}}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireStringField(json, "paletteId", "Field 'paletteId' must be a string");
    }

    [[nodiscard]] static PaletteControl::GetPaletteQuery fromJsonObject(const JsonObjectConst& json)
    {
        PaletteControl::GetPaletteQuery query;
        query.paletteId = json["paletteId"] | "";
        return query;
    }
};

} // namespace PicoLED