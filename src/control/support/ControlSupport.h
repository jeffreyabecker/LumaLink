#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "control/CommandBus.h"
#include "control/QueryBus.h"
#include "control/contracts/catalog/ControlCatalogContracts.h"
#include "util/Json.h"

namespace PicoLED
{

struct ControlRequestEnvelope
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["kind","id","correlationId"],"properties":{"kind":{"type":"string"},"id":{"type":"string"},"correlationId":{"type":"integer"},"actor":{"type":"string"},"payload":{"type":["object","array"]},"payloadJson":{"type":"string"}}})json";

    ControlContractKind kind = ControlContractKind::Command;
    std::string id;
    uint32_t correlationId = 0;
    std::string actor;
    std::string payloadJson;

    [[nodiscard]] static ControlRequestEnvelope fromJsonObject(const JsonObjectConst& json)
    {
        ControlRequestEnvelope envelope;
        envelope.kind = controlContractKindFromString(json["kind"] | "command");
        envelope.id = json["id"] | "";
        envelope.correlationId = json["correlationId"] | 0;
        envelope.actor = json["actor"] | "";

        if (!json["payloadJson"].isNull())
        {
            envelope.payloadJson = json["payloadJson"] | "";
        }
        else if (!json["payload"].isNull())
        {
            serializeJson(json["payload"], envelope.payloadJson);
        }

        return envelope;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["kind"] = controlContractKindName(kind);
        json["id"] = id.c_str();
        json["correlationId"] = correlationId;
        if (!actor.empty())
        {
            json["actor"] = actor.c_str();
        }

        if (!payloadJson.empty())
        {
            JsonDocument payloadDocument;
            if (deserializeJson(payloadDocument, payloadJson) == DeserializationError::Ok)
            {
                json["payload"] = payloadDocument.as<JsonVariantConst>();
            }
            else
            {
                json["payloadJson"] = payloadJson.c_str();
            }
        }

        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct ControlResponseEnvelope
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["ok","code","message","correlationId"],"properties":{"ok":{"type":"boolean"},"code":{"type":"string"},"message":{"type":"string"},"correlationId":{"type":"integer"},"stateVersion":{"type":"integer"},"renderAppliedStateVersion":{"type":"integer"},"catalogGeneration":{"type":"integer"},"payloadJson":{"type":"string"}}})json";

    bool ok = false;
    std::string code;
    std::string message;
    uint32_t correlationId = 0;
    std::optional<uint32_t> stateVersion;
    std::optional<uint32_t> renderAppliedStateVersion;
    std::optional<uint32_t> catalogGeneration;
    std::string payloadJson;

    [[nodiscard]] static ControlResponseEnvelope fromJsonObject(const JsonObjectConst& json)
    {
        ControlResponseEnvelope envelope;
        envelope.ok = json["ok"] | false;
        envelope.code = json["code"] | "";
        envelope.message = json["message"] | "";
        envelope.correlationId = json["correlationId"] | 0;

        if (!json["stateVersion"].isNull())
        {
            envelope.stateVersion = json["stateVersion"].as<uint32_t>();
        }

        if (!json["renderAppliedStateVersion"].isNull())
        {
            envelope.renderAppliedStateVersion = json["renderAppliedStateVersion"].as<uint32_t>();
        }

        if (!json["catalogGeneration"].isNull())
        {
            envelope.catalogGeneration = json["catalogGeneration"].as<uint32_t>();
        }

        envelope.payloadJson = json["payloadJson"] | "";
        return envelope;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["ok"] = ok;
        json["code"] = code.c_str();
        json["message"] = message.c_str();
        json["correlationId"] = correlationId;
        writeOptional(json, "stateVersion", stateVersion);
        writeOptional(json, "renderAppliedStateVersion", renderAppliedStateVersion);
        writeOptional(json, "catalogGeneration", catalogGeneration);
        if (!payloadJson.empty())
        {
            json["payloadJson"] = payloadJson.c_str();
        }
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

template <typename TCommand>
    requires IsCommandContract<TCommand>
[[nodiscard]] ControlContractDescriptor makeCommandContractDescriptor(std::string_view provider,
                                                                      std::string_view responseSchema = {})
{
    ControlContractDescriptor descriptor;
    descriptor.id = std::string(busTypeKey<TCommand>());
    descriptor.kind = ControlContractKind::Command;
    descriptor.provider = std::string(provider);
    descriptor.requestSchema = std::string(jsonSchema<TCommand>());
    descriptor.responseSchema = std::string(responseSchema);
    descriptor.enabled = true;
    descriptor.stateMutating = true;
    return descriptor;
}

template <typename TQuery, typename TResponse>
    requires IsCommandContract<TQuery> && IsReadModelContract<TResponse>
[[nodiscard]] ControlContractDescriptor makeQueryContractDescriptor(std::string_view provider)
{
    ControlContractDescriptor descriptor;
    descriptor.id = std::string(busTypeKey<TQuery>());
    descriptor.kind = ControlContractKind::Query;
    descriptor.provider = std::string(provider);
    descriptor.requestSchema = std::string(jsonSchema<TQuery>());
    descriptor.responseSchema = std::string(jsonSchema<TResponse>());
    descriptor.enabled = true;
    descriptor.stateMutating = false;
    return descriptor;
}

[[nodiscard]] inline ControlResponseEnvelope
makeCommandResponseEnvelope(const CommandResult& result,
                            const std::optional<uint32_t> renderAppliedStateVersion = std::nullopt,
                            const std::optional<uint32_t> catalogGeneration = std::nullopt)
{
    ControlResponseEnvelope envelope;
    envelope.ok = result.ok;
    envelope.code = result.code;
    envelope.message = result.message;
    envelope.correlationId = result.correlationId;
    envelope.stateVersion = result.newStateVersion;
    envelope.renderAppliedStateVersion = renderAppliedStateVersion;
    envelope.catalogGeneration = catalogGeneration;
    return envelope;
}

[[nodiscard]] inline ControlResponseEnvelope
makeErrorResponseEnvelope(uint32_t correlationId, std::string code, std::string message,
                          const std::optional<uint32_t> catalogGeneration = std::nullopt)
{
    ControlResponseEnvelope envelope;
    envelope.ok = false;
    envelope.code = std::move(code);
    envelope.message = std::move(message);
    envelope.correlationId = correlationId;
    envelope.catalogGeneration = catalogGeneration;
    return envelope;
}

template <typename TValue> [[nodiscard]] const TValue& unwrapControlPayloadValue(const TValue& value)
{
    return value;
}

template <typename TValue>
[[nodiscard]] const TValue& unwrapControlPayloadValue(const std::reference_wrapper<const TValue>& value)
{
    return value.get();
}

template <typename TPayload>
    requires IsCommandContract<TPayload>
[[nodiscard]] std::optional<TPayload> parseControlPayload(const ControlRequestEnvelope& envelope)
{
    JsonDocument payloadDocument;
    if (!envelope.payloadJson.empty())
    {
        if (deserializeJson(payloadDocument, envelope.payloadJson) != DeserializationError::Ok)
        {
            return std::nullopt;
        }
    }
    else
    {
        payloadDocument.to<JsonObject>();
    }

    return fromJsonObject<TPayload>(payloadDocument.as<JsonObjectConst>());
}

template <typename TResponse>
    requires IsQueryResponseContract<TResponse>
[[nodiscard]] ControlResponseEnvelope
makeQueryResponseEnvelope(const QueryResult<TResponse>& result,
                          const std::optional<uint32_t> catalogGeneration = std::nullopt,
                          const std::optional<uint32_t> renderAppliedStateVersion = std::nullopt)
{
    ControlResponseEnvelope envelope;
    envelope.ok = result.ok;
    envelope.code = result.code;
    envelope.message = result.message;
    envelope.correlationId = result.correlationId;
    envelope.catalogGeneration = catalogGeneration;
    envelope.renderAppliedStateVersion = renderAppliedStateVersion;

    if (result.response.has_value())
    {
        const auto& responseValue = unwrapControlPayloadValue(*result.response);
        envelope.stateVersion = responseValue.stateVersion;

        const JsonDocument payloadDocument = toJsonDocument(responseValue);
        serializeJson(payloadDocument, envelope.payloadJson);
    }

    return envelope;
}

} // namespace PicoLED