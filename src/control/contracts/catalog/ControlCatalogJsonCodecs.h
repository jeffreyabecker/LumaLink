#pragma once

#include "util/Json.h"

namespace PicoLED
{

template <> struct JsonContractTraits<ControlContractDescriptor>
{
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

    [[nodiscard]] static JsonDocument toJsonDocument(const ControlContractDescriptor& descriptor)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["id"] = descriptor.id.c_str();
        json["kind"] = controlContractKindName(descriptor.kind);
        json["provider"] = descriptor.provider.c_str();
        json["requestSchema"] = descriptor.requestSchema.c_str();
        json["responseSchema"] = descriptor.responseSchema.c_str();
        json["enabled"] = descriptor.enabled;
        json["stateMutating"] = descriptor.stateMutating;
        return document;
    }
};

template <> struct JsonContractTraits<GetControlCatalogQuery>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return JsonValidationResult::success();
    }

    [[nodiscard]] static GetControlCatalogQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetControlCatalogQuery{};
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const GetControlCatalogQuery& query)
    {
        (void)query;
        JsonDocument document;
        document.to<JsonObject>();
        return document;
    }
};

template <> struct JsonContractTraits<ControlCatalogReadModel>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","catalogGeneration","contracts"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"catalogGeneration":{"type":"integer"},"contracts":{"type":"array","items":{"type":"object"}}}})json";

    [[nodiscard]] static ControlCatalogReadModel fromJsonObject(const JsonObjectConst& json)
    {
        ControlCatalogReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.stateVersion = json["stateVersion"] | 0;
        model.catalogGeneration = json["catalogGeneration"] | 0;

        for (JsonVariantConst contractValue : json["contracts"].as<JsonArrayConst>())
        {
            model.contracts.push_back(
                PicoLED::fromJsonObject<ControlContractDescriptor>(contractValue.as<JsonObjectConst>()));
        }

        return model;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const ControlCatalogReadModel& model)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = model.schemaVersion;
        json["stateVersion"] = model.stateVersion;
        json["catalogGeneration"] = model.catalogGeneration;

        JsonArray contractsJson = json["contracts"].to<JsonArray>();
        for (const ControlContractDescriptor& descriptor : model.contracts)
        {
            JsonDocument contractDocument = PicoLED::toJsonDocument(descriptor);
            JsonObject contractJson = contractsJson.add<JsonObject>();
            contractJson.set(contractDocument.as<JsonObjectConst>());
        }

        return document;
    }
};

} // namespace PicoLED