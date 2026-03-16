#pragma once

#include <string>
#include <vector>

#include "kernel/EffectRegistration.h"
#include "util/Json.h"

namespace PicoLED
{

namespace PaletteControl
{

struct PaletteCatalogEntryReadModel
{
    std::string id;
    std::string displayName;
    std::vector<Render::EffectParameterDescriptor> parameters;

    [[nodiscard]] static PaletteCatalogEntryReadModel fromJsonObject(const JsonObjectConst& json)
    {
        PaletteCatalogEntryReadModel model;
        model.id = json["id"] | "";
        model.displayName = json["displayName"] | "";

        for (JsonVariantConst parameterValue : json["parameters"].as<JsonArrayConst>())
        {
            model.parameters.push_back(
                Render::EffectParameterDescriptor::fromJsonObject(parameterValue.as<JsonObjectConst>()));
        }

        return model;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["id"] = id.c_str();
        json["displayName"] = displayName.c_str();

        JsonArray parametersJson = json["parameters"].to<JsonArray>();
        for (const Render::EffectParameterDescriptor& parameter : parameters)
        {
            JsonObject parameterJson = parametersJson.add<JsonObject>();
            parameter.writeJsonObject(parameterJson);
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