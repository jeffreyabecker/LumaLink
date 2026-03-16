#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "msgbus/MessageRuntime.h"
#include "util/Json.h"

namespace PicoLED
{

struct JsonMessageRequestEnvelope
{
    std::string messageId;
    JsonDocument payloadDocument;
    bool hasPayload = false;

    [[nodiscard]] static JsonMessageRequestEnvelope fromJsonObject(const JsonObjectConst& json)
    {
        JsonMessageRequestEnvelope envelope;
        envelope.messageId = json["messageId"] | "";

        if (!json["payload"].isNull())
        {
            envelope.payloadDocument.set(json["payload"].as<JsonVariantConst>());
            envelope.hasPayload = true;
        }
        else
        {
            envelope.payloadDocument.to<JsonObject>();
        }

        return envelope;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["messageId"] = messageId.c_str();

        if (hasPayload)
        {
            json["payload"] = payloadDocument.as<JsonVariantConst>();
        }

        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct JsonMessageResponseEnvelope
{
    std::string messageId;
    bool ok = false;
    std::string code;
    std::string message;
    uint32_t correlationId = 0;
    JsonDocument payloadDocument;
    bool hasPayload = false;

    [[nodiscard]] static JsonMessageResponseEnvelope fromJsonObject(const JsonObjectConst& json)
    {
        JsonMessageResponseEnvelope envelope;
        envelope.messageId = json["messageId"] | "";
        envelope.ok = json["ok"] | false;
        envelope.code = json["code"] | "";
        envelope.message = json["message"] | "";
        envelope.correlationId = json["correlationId"] | 0;

        if (!json["payload"].isNull())
        {
            envelope.payloadDocument.set(json["payload"].as<JsonVariantConst>());
            envelope.hasPayload = true;
        }

        return envelope;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["messageId"] = messageId.c_str();
        json["ok"] = ok;
        json["code"] = code.c_str();
        json["message"] = message.c_str();
        json["correlationId"] = correlationId;

        if (hasPayload)
        {
            json["payload"] = payloadDocument.as<JsonVariantConst>();
        }

        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct JsonMessageRequestParseResult
{
    std::optional<JsonMessageRequestEnvelope> envelope;
    std::string code;
    std::string message;
};

[[nodiscard]] inline JsonMessageRequestParseResult parseJsonMessageRequestEnvelope(const JsonDocument& requestDocument)
{
    const JsonVariantConst root = requestDocument.as<JsonVariantConst>();
    if (!root.is<JsonObjectConst>())
    {
        return JsonMessageRequestParseResult{
            .envelope = std::nullopt,
            .code = "MSG_REQUEST_INVALID",
            .message = "Request body must be a JSON object",
        };
    }

    const JsonObjectConst json = root.as<JsonObjectConst>();
    if (!json["messageId"].is<const char*>())
    {
        return JsonMessageRequestParseResult{
            .envelope = std::nullopt,
            .code = "MSG_REQUEST_INVALID",
            .message = "Request field 'messageId' must be a string",
        };
    }

    if (!json["payload"].isNull())
    {
        const JsonVariantConst payload = json["payload"].as<JsonVariantConst>();
        if (!payload.is<JsonObjectConst>() && !payload.is<JsonArrayConst>())
        {
            return JsonMessageRequestParseResult{
                .envelope = std::nullopt,
                .code = "MSG_REQUEST_INVALID",
                .message = "Request field 'payload' must be a JSON object or array when present",
            };
        }
    }

    return JsonMessageRequestParseResult{
        .envelope = JsonMessageRequestEnvelope::fromJsonObject(json),
        .code = {},
        .message = {},
    };
}

[[nodiscard]] inline JsonMessageResponseEnvelope makeJsonMessageErrorResponseEnvelope(std::string_view messageId,
                                                                                      MessageDispatchError error)
{
    JsonMessageResponseEnvelope envelope;
    envelope.messageId = std::string(messageId);
    envelope.ok = false;
    envelope.code = std::move(error.code);
    envelope.message = std::move(error.message);
    envelope.correlationId = error.correlationId;
    envelope.hasPayload = false;
    return envelope;
}

template <typename TResult>
[[nodiscard]] inline JsonMessageResponseEnvelope
makeJsonMessageSuccessResponseEnvelope(std::string_view messageId, const NormalizedMessageResult<TResult>& result,
                                       const JsonDocument& payloadDocument)
{
    JsonMessageResponseEnvelope envelope;
    envelope.messageId = std::string(messageId);
    envelope.ok = result.ok;
    envelope.code = result.code;
    envelope.message = result.message;
    envelope.correlationId = result.correlationId;
    envelope.payloadDocument.set(payloadDocument.as<JsonVariantConst>());
    envelope.hasPayload = true;
    return envelope;
}

} // namespace PicoLED
