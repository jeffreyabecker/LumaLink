#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "util/Json.h"

namespace PicoLED::MsgBus::Control
{

struct TransportBindingParameter
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["sourceKind","sourceName","payloadField","required"],"properties":{"sourceKind":{"type":"string"},"sourceName":{"type":"string"},"payloadField":{"type":"string"},"required":{"type":"boolean"}}})json";

    std::string sourceKind;
    std::string sourceName;
    std::string payloadField;
    bool required = true;

    auto operator==(const TransportBindingParameter&) const -> bool = default;
};

struct TransportBindingDescriptor
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["transportId","bindingKind","addressTemplate","successSemantic","parameters"],"properties":{"transportId":{"type":"string"},"bindingKind":{"type":"string"},"addressTemplate":{"type":"string"},"successSemantic":{"type":"string"},"parameters":{"type":"array","items":{"type":"object","required":["sourceKind","sourceName","payloadField","required"],"properties":{"sourceKind":{"type":"string"},"sourceName":{"type":"string"},"payloadField":{"type":"string"},"required":{"type":"boolean"}}}}}})json";

    std::string transportId;
    std::string bindingKind;
    std::string addressTemplate;
    std::string successSemantic;
    std::vector<TransportBindingParameter> parameters{};

    auto operator==(const TransportBindingDescriptor&) const -> bool = default;
};

struct ControlCatalogEntry
{
    static constexpr std::string_view JsonSchema =
        R"json({
            "type": "object",
            "required": ["messageId", "requestSchema", "responseSchema", "transportBindings"],
            "properties": {
                "messageId": { "type": "string" },
                "requestSchema": { "type": "object" },
                "responseSchema": { "type": "object" },
                "transportBindings": {
                    "type": "array",
                    "items": {
                        "type": "object",
                        "required": ["transportId", "bindingKind", "addressTemplate", "successSemantic", "parameters"],
                        "properties": {
                            "transportId": { "type": "string" },
                            "bindingKind": { "type": "string" },
                            "addressTemplate": { "type": "string" },
                            "successSemantic": { "type": "string" },
                            "parameters": {
                                "type": "array",
                                "items": {
                                    "type": "object",
                                    "required": ["sourceKind", "sourceName", "payloadField", "required"],
                                    "properties": {
                                        "sourceKind": { "type": "string" },
                                        "sourceName": { "type": "string" },
                                        "payloadField": { "type": "string" },
                                        "required": { "type": "boolean" }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        })json";

    std::string messageId;
    std::string requestSchema;
    std::string responseSchema;
    std::vector<TransportBindingDescriptor> transportBindings;
};

struct ControlCatalogSnapshot
{
    static constexpr std::string_view JsonSchema =
        R"json({
            "type": "object",
            "required": ["schemaVersion", "registrationVersion", "messages"],
            "properties": {
                "schemaVersion": { "type": "integer" },
                "registrationVersion": { "type": "integer" },
                "messages": {
                    "type": "array",
                    "items": {
                        "type": "object",
                        "required": ["messageId", "requestSchema", "responseSchema", "transportBindings"],
                        "properties": {
                            "messageId": { "type": "string" },
                            "requestSchema": { "type": "object" },
                            "responseSchema": { "type": "object" },
                            "transportBindings": {
                                "type": "array",
                                "items": {
                                    "type": "object",
                                    "required": ["transportId", "bindingKind", "addressTemplate", "successSemantic", "parameters"],
                                    "properties": {
                                        "transportId": { "type": "string" },
                                        "bindingKind": { "type": "string" },
                                        "addressTemplate": { "type": "string" },
                                        "successSemantic": { "type": "string" },
                                        "parameters": {
                                            "type": "array",
                                            "items": {
                                                "type": "object",
                                                "required": ["sourceKind", "sourceName", "payloadField", "required"],
                                                "properties": {
                                                    "sourceKind": { "type": "string" },
                                                    "sourceName": { "type": "string" },
                                                    "payloadField": { "type": "string" },
                                                    "required": { "type": "boolean" }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        })json";

    uint32_t schemaVersion = 4;
    uint32_t registrationVersion = 0;
    std::vector<ControlCatalogEntry> messages;
};

struct GetControlCatalogMessage
{
    static constexpr std::string_view MessageId = "control.catalog.get";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    using Result = ControlCatalogSnapshot;
};

[[nodiscard]] inline GetControlCatalogMessage parseGetControlCatalogMessage(const JsonObjectConst& json)
{
    (void)json;
    return GetControlCatalogMessage{};
}

[[nodiscard]] inline TransportBindingDescriptor
makeHttpTransportBinding(std::string_view bindingKind, std::string_view addressTemplate,
                         std::string_view successSemantic,
                         const std::initializer_list<TransportBindingParameter> parameters = {})
{
    TransportBindingDescriptor binding;
    binding.transportId = "http";
    binding.bindingKind = std::string(bindingKind);
    binding.addressTemplate = std::string(addressTemplate);
    binding.successSemantic = std::string(successSemantic);
    binding.parameters.assign(parameters.begin(), parameters.end());
    return binding;
}

[[nodiscard]] inline TransportBindingDescriptor
makeHttpGetTransportBinding(std::string_view addressTemplate,
                            const std::initializer_list<TransportBindingParameter> parameters = {})
{
    return makeHttpTransportBinding("rest.GET", addressTemplate, "http.200", parameters);
}

[[nodiscard]] inline TransportBindingDescriptor
makeHttpPostTransportBinding(std::string_view addressTemplate,
                             const std::initializer_list<TransportBindingParameter> parameters = {})
{
    return makeHttpTransportBinding("rest.POST", addressTemplate, "http.200", parameters);
}

[[nodiscard]] inline TransportBindingDescriptor
makeHttpPutTransportBinding(std::string_view addressTemplate,
                            const std::initializer_list<TransportBindingParameter> parameters = {})
{
    return makeHttpTransportBinding("rest.PUT", addressTemplate, "http.200", parameters);
}

[[nodiscard]] inline TransportBindingDescriptor
makeHttpDeleteTransportBinding(std::string_view addressTemplate,
                               const std::initializer_list<TransportBindingParameter> parameters = {})
{
    return makeHttpTransportBinding("rest.DELETE", addressTemplate, "http.204", parameters);
}

[[nodiscard]] inline TransportBindingParameter makeTransportBindingParameter(std::string_view sourceKind,
                                                                             std::string_view sourceName,
                                                                             std::string_view payloadField,
                                                                             const bool required = true)
{
    return TransportBindingParameter{
        .sourceKind = std::string(sourceKind),
        .sourceName = std::string(sourceName),
        .payloadField = std::string(payloadField),
        .required = required,
    };
}

[[nodiscard]] inline std::vector<TransportBindingDescriptor>
makeRequestReplyTransportBindings(const std::string_view messageId,
                                  const std::initializer_list<TransportBindingDescriptor> transportBindings = {},
                                  const bool includeWebsocketRpc = false)
{
    std::vector<TransportBindingDescriptor> bindings(transportBindings.begin(), transportBindings.end());

    if (includeWebsocketRpc)
    {
        bindings.push_back(TransportBindingDescriptor{
            .transportId = "websocket.rpc",
            .bindingKind = "request-reply",
            .addressTemplate = std::string(messageId),
            .successSemantic = "envelope.ok",
            .parameters = {},
        });
    }

    return bindings;
}

[[nodiscard]] inline JsonDocument serializeTransportBindingParameter(const TransportBindingParameter& parameter)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["sourceKind"] = parameter.sourceKind.c_str();
    json["sourceName"] = parameter.sourceName.c_str();
    json["payloadField"] = parameter.payloadField.c_str();
    json["required"] = parameter.required;
    return document;
}

[[nodiscard]] inline JsonDocument serializeTransportBindingDescriptor(const TransportBindingDescriptor& binding)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["transportId"] = binding.transportId.c_str();
    json["bindingKind"] = binding.bindingKind.c_str();
    json["addressTemplate"] = binding.addressTemplate.c_str();
    json["successSemantic"] = binding.successSemantic.c_str();

    JsonArray parametersJson = json["parameters"].to<JsonArray>();
    for (const TransportBindingParameter& parameter : binding.parameters)
    {
        parametersJson.add(serializeTransportBindingParameter(parameter).as<JsonObjectConst>());
    }

    return document;
}

[[nodiscard]] inline JsonDocument serializeTransportBindings(const std::vector<TransportBindingDescriptor>& bindings)
{
    JsonDocument document;
    JsonArray bindingsJson = document.to<JsonArray>();
    for (const TransportBindingDescriptor& binding : bindings)
    {
        bindingsJson.add(serializeTransportBindingDescriptor(binding).as<JsonObjectConst>());
    }

    return document;
}

[[nodiscard]] inline JsonDocument materializeSchemaJson(std::string_view schemaText)
{
    JsonDocument schemaDocument;

    if (schemaText.empty())
    {
        schemaDocument.to<JsonObject>();
        return schemaDocument;
    }

    const DeserializationError error =
        deserializeJson(schemaDocument, schemaText.data(), schemaText.size(), DeserializationOption::NestingLimit(64));
    if (!error && schemaDocument.as<JsonVariantConst>().is<JsonObjectConst>())
    {
        return schemaDocument;
    }

    JsonObject fallback = schemaDocument.to<JsonObject>();
    const std::string rawSchema(schemaText);
    fallback["raw"] = rawSchema.c_str();
    return schemaDocument;
}

[[nodiscard]] inline JsonDocument serializeControlCatalogEntry(const ControlCatalogEntry& entry)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["messageId"] = entry.messageId.c_str();
    json["requestSchema"] = materializeSchemaJson(entry.requestSchema).as<JsonObjectConst>();
    json["responseSchema"] = materializeSchemaJson(entry.responseSchema).as<JsonObjectConst>();
    json["transportBindings"] = serializeTransportBindings(entry.transportBindings).as<JsonArrayConst>();
    return document;
}

[[nodiscard]] inline JsonDocument serializeControlCatalogSnapshot(const ControlCatalogSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["registrationVersion"] = snapshot.registrationVersion;

    JsonArray messagesJson = json["messages"].to<JsonArray>();
    for (const ControlCatalogEntry& entry : snapshot.messages)
    {
        messagesJson.add(serializeControlCatalogEntry(entry).as<JsonObjectConst>());
    }

    return document;
}

} // namespace PicoLED::MsgBus::Control