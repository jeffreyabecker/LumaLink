#pragma once

#include <cstdint>
#include <vector>

#include "control/contracts/effects/readmodels/EffectCatalogEntryReadModel.h"
#include "util/Json.h"

namespace PicoLED
{

namespace EffectControl
{

struct EffectCatalogReadModel
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","catalogVersion","effects"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"catalogVersion":{"type":"integer"},"effects":{"type":"array","items":{"type":"object"}}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t catalogVersion = 0;
    std::vector<EffectCatalogEntryReadModel> effects;

    [[nodiscard]] static EffectCatalogReadModel fromJsonObject(const JsonObjectConst& json)
    {
        EffectCatalogReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.catalogVersion = json["catalogVersion"] | 0;

        for (JsonVariantConst effectValue : json["effects"].as<JsonArrayConst>())
        {
            model.effects.push_back(EffectCatalogEntryReadModel::fromJsonObject(effectValue.as<JsonObjectConst>()));
        }

        return model;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        json["catalogVersion"] = catalogVersion;

        JsonArray effectsJson = json["effects"].to<JsonArray>();
        for (const EffectCatalogEntryReadModel& effect : effects)
        {
            JsonObject effectJson = effectsJson.add<JsonObject>();
            effect.writeJsonObject(effectJson);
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

} // namespace EffectControl

} // namespace PicoLED