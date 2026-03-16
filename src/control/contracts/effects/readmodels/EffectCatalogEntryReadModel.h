#pragma once

#include <string>
#include <vector>

#include "kernel/EffectRegistration.h"
#include "util/Json.h"

namespace PicoLED
{

namespace EffectControl
{

struct EffectCatalogEntryReadModel
{
    std::string id;
    std::string displayName;
    std::string sourceModule;
    std::string description;
    std::string tags;
    std::vector<Render::EffectParameterDescriptor> parameters;

    [[nodiscard]] static EffectCatalogEntryReadModel fromJsonObject(const JsonObjectConst& json)
    {
        EffectCatalogEntryReadModel model;
        model.id = json["id"] | "";
        model.displayName = json["displayName"] | "";
        model.sourceModule = json["sourceModule"] | "";
        model.description = json["description"] | "";
        model.tags = json["tags"] | "";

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
        json["sourceModule"] = sourceModule.c_str();
        json["description"] = description.c_str();
        json["tags"] = tags.c_str();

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

} // namespace EffectControl

} // namespace PicoLED
