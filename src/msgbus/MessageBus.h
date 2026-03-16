#pragma once

#include <functional>
#include <optional>

#include "expected.hpp"
#include "msgbus/MessageRuntime.h"
#include "msgbus/OwnedMessageRegistry.h"
#include "util/Json.h"

namespace PicoLED
{

template <typename TMessage, typename TResult = typename TMessage::Result>
    requires requires {
        { TMessage::MessageId } -> std::convertible_to<std::string_view>;
        typename TMessage::Result;
    }
struct HandlerRegistration
{
    std::string_view messageId;
    std::string_view messageSchema;
    std::string_view responseSchema;
    std::function<MessageDispatchResult<TResult>(TMessage&&, const MessageContext&)> invoke;
    std::function<std::expected<TMessage, MessageDispatchError>(JsonObjectConst, const MessageContext&)>
        deserializePayload;
    std::function<std::expected<JsonDocument, MessageDispatchError>(TResult, const MessageContext&)> serializeResult;
};

class MessageBus
{
  public:
    template <typename TMessage>
        requires requires {
            { TMessage::MessageId } -> std::convertible_to<std::string_view>;
            typename TMessage::Result;
        }
    [[nodiscard]] bool hasHandler() const
    {
        return registry_.findRegistration(TMessage::MessageId) != nullptr;
    }

    template <typename TMessage, typename TResult = typename TMessage::Result>
        requires requires {
            { TMessage::MessageId } -> std::convertible_to<std::string_view>;
            typename TMessage::Result;
        }
    [[nodiscard]] bool registerHandler(std::string_view owner, HandlerRegistration<TMessage, TResult> registration)
    {
        static_assert(std::same_as<TResult, typename TMessage::Result>);

        if (registration.messageId.empty())
        {
            registration.messageId = TMessage::MessageId;
        }

        if (registration.messageId != TMessage::MessageId)
        {
            return false;
        }

        if (!registration.deserializePayload)
        {
            registration.deserializePayload = makeDefaultDeserializePayload<TMessage>(registration.messageSchema);
        }

        if (!registration.serializeResult)
        {
            registration.serializeResult = makeDefaultSerializeResult<TResult>(registration.responseSchema);
        }

        if (!registration.invoke || !registration.deserializePayload || !registration.serializeResult)
        {
            return false;
        }

        auto invokeTyped = registration.invoke;
        auto invokeFromJson = std::move(registration.invoke);
        auto deserializePayload = std::move(registration.deserializePayload);
        auto serializeResult = std::move(registration.serializeResult);

        return registry_.registerHandler(OwnedHandlerRegistration{
            .messageId = registration.messageId,
            .messageSchema = registration.messageSchema,
            .responseSchema = registration.responseSchema,
            .owner = owner,
            .messageTypeToken = typeToken<TMessage>(),
            .invokeTyped = [invokeTyped = std::move(invokeTyped)](void* message, const MessageContext& context,
                                                                  void* result) -> MessageDispatchResult<bool>
            {
                auto invoked = invokeTyped(std::move(*static_cast<TMessage*>(message)), context);
                if (!invoked.has_value())
                {
                    return std::unexpected(normalizeMessageDispatchErrors(std::move(invoked.error()), context));
                }

                *static_cast<TResult*>(result) = std::move(invoked.value());
                return true;
            },
            .dispatchPayload =
                [deserializePayload = std::move(deserializePayload), invokeFromJson = std::move(invokeFromJson),
                 serializeResult = std::move(serializeResult), responseSchema = registration.responseSchema](
                    JsonObjectConst payload, const MessageContext& context) -> MessageDispatchResult<JsonDocument>
            {
                auto decoded = deserializePayload(payload, context);
                if (!decoded.has_value())
                {
                    return std::unexpected(std::vector{normalizeMessageDispatchError(
                        std::move(decoded.error()), context, "MSG_PAYLOAD_INVALID", "Message payload is invalid")});
                }

                auto invoked = invokeFromJson(std::move(decoded.value()), context);
                if (!invoked.has_value())
                {
                    return std::unexpected(normalizeMessageDispatchErrors(std::move(invoked.error()), context));
                }

                auto serialized = serializeResult(std::move(invoked.value()), context);
                if (!serialized.has_value())
                {
                    return std::unexpected(std::vector{normalizeMessageDispatchError(std::move(serialized.error()),
                                                                                     context, "MSG_RESPONSE_INVALID",
                                                                                     "Message response is invalid")});
                }

                if (responseSchema.empty() && !serialized.value().template as<JsonVariantConst>().isNull())
                {
                    return std::unexpected(std::vector{normalizeMessageDispatchError(
                        MessageDispatchError::failed(
                            0, "MSG_RESPONSE_INVALID",
                            "Message response must be empty when no response schema is declared"),
                        context, "MSG_RESPONSE_INVALID", "Message response is invalid")});
                }

                return std::move(serialized.value());
            },
        });
    }

    template <typename TMessage>
        requires requires {
            { TMessage::MessageId } -> std::convertible_to<std::string_view>;
            typename TMessage::Result;
        }
    [[nodiscard]] MessageDispatchResult<typename TMessage::Result>
    dispatch(const TMessage& message, std::string_view source, std::optional<uint32_t> correlationId = std::nullopt,
             std::optional<uint32_t> timestampMs = std::nullopt) const
    {
        return dispatchWithContext(message, makeMessageContext(source, correlationId, timestampMs));
    }

    [[nodiscard]] JsonDocument dispatchToJsonDocument(JsonObjectConst requestEnvelope, std::string_view source,
                                                      std::optional<uint32_t> correlationId = std::nullopt,
                                                      std::optional<uint32_t> timestampMs = std::nullopt) const
    {
        const MessageContext context = makeEnvelopeMessageContext(requestEnvelope, source, correlationId, timestampMs);

        if (requestEnvelope.isNull())
        {
            return makeErrorResponseDocument(
                {}, std::vector{normalizeMessageDispatchError(
                        MessageDispatchError::failed(0, "MSG_REQUEST_INVALID", "Request body must be a JSON object"),
                        context, "MSG_REQUEST_INVALID", "Message request is invalid")});
        }

        if (!requestEnvelope["messageId"].is<const char*>())
        {
            return makeErrorResponseDocument(
                {}, std::vector{normalizeMessageDispatchError(
                        MessageDispatchError::failed(0, "MSG_REQUEST_INVALID",
                                                     "Request field 'messageId' must be a string"),
                        context, "MSG_REQUEST_INVALID", "Message request is invalid")});
        }

        const std::string_view requestMessageId = requestEnvelope["messageId"] | "";
        const auto* registration = registry_.findRegistration(requestMessageId);
        if (registration == nullptr || !registration->dispatchPayload)
        {
            return makeErrorResponseDocument(requestMessageId,
                                             std::vector{MessageDispatchError::unsupported(context.correlationId)});
        }

        JsonObjectConst payload;
        if (!registration->messageSchema.empty())
        {
            if (requestEnvelope["payload"].isNull())
            {
                return makeErrorResponseDocument(
                    requestMessageId, std::vector{normalizeMessageDispatchError(
                                          MessageDispatchError::failed(
                                              0, "MSG_REQUEST_INVALID",
                                              "Request field 'payload' is required when a message schema is declared"),
                                          context, "MSG_REQUEST_INVALID", "Message request is invalid")});
            }

            if (!requestEnvelope["payload"].is<JsonObjectConst>())
            {
                return makeErrorResponseDocument(
                    requestMessageId, std::vector{normalizeMessageDispatchError(
                                          MessageDispatchError::failed(0, "MSG_REQUEST_INVALID",
                                                                       "Request field 'payload' must be a JSON object"),
                                          context, "MSG_REQUEST_INVALID", "Message request is invalid")});
            }

            payload = requestEnvelope["payload"].as<JsonObjectConst>();
        }

        const auto payloadResult = registration->dispatchPayload(payload, context);
        if (!payloadResult.has_value())
        {
            return makeErrorResponseDocument(requestMessageId, payloadResult.error());
        }

        return makeSuccessResponseDocument(requestMessageId, context, payloadResult.value());
    }

    void unregisterOwner(std::string_view owner) { registry_.unregisterOwner(owner); }

    [[nodiscard]] std::vector<std::string> registeredMessageIdsForOwner(std::string_view owner) const
    {
        return registry_.registeredMessageIdsForOwner(owner);
    }

    [[nodiscard]] std::size_t handlerCount() const { return registry_.handlerCount(); }

  private:
    template <typename TMessage>
        requires requires {
            { TMessage::MessageId } -> std::convertible_to<std::string_view>;
            typename TMessage::Result;
        }
    [[nodiscard]] MessageDispatchResult<typename TMessage::Result>
    dispatchWithContext(TMessage message, const MessageContext& context) const
    {
        auto* registration = findTypedRegistration<TMessage>();
        if (registration == nullptr)
        {
            return std::unexpected(std::vector{MessageDispatchError::unsupported(context.correlationId)});
        }

        typename TMessage::Result result;
        auto invoked = registration->invokeTyped(&message, context, &result);
        if (!invoked.has_value())
        {
            return std::unexpected(std::move(invoked.error()));
        }

        return result;
    }

    template <typename T> [[nodiscard]] static const void* typeToken()
    {
        static constexpr int Token = 0;
        return &Token;
    }

    struct OwnedHandlerRegistration
    {
        std::string_view messageId;
        std::string_view messageSchema;
        std::string_view responseSchema;
        std::string_view owner;
        const void* messageTypeToken = nullptr;
        std::function<MessageDispatchResult<bool>(void*, const MessageContext&, void*)> invokeTyped;
        std::function<MessageDispatchResult<JsonDocument>(JsonObjectConst, const MessageContext&)> dispatchPayload;
    };

    template <typename TMessage>
    [[nodiscard]] static std::function<std::expected<TMessage, MessageDispatchError>(JsonObjectConst,
                                                                                     const MessageContext&)>
    makeDefaultDeserializePayload(std::string_view messageSchema)
    {
        if constexpr (IsJsonDecodable<TMessage>)
        {
            return [](JsonObjectConst payload, const MessageContext&) -> std::expected<TMessage, MessageDispatchError>
            {
                const JsonValidationResult validation = validateJsonObject<TMessage>(payload);
                if (!validation.ok)
                {
                    return std::unexpected(MessageDispatchError::failed(
                        0, validation.code.empty() ? "MSG_PAYLOAD_INVALID" : std::move(validation.code),
                        validation.message.empty() ? "Message payload is invalid" : std::move(validation.message)));
                }

                return fromJsonObject<TMessage>(payload);
            };
        }

        if constexpr (std::default_initializable<TMessage>)
        {
            if (messageSchema.empty())
            {
                return [](JsonObjectConst, const MessageContext&) -> std::expected<TMessage, MessageDispatchError>
                { return TMessage{}; };
            }
        }

        return {};
    }

    template <typename TResult>
    [[nodiscard]] static std::function<std::expected<JsonDocument, MessageDispatchError>(TResult,
                                                                                         const MessageContext&)>
    makeDefaultSerializeResult(std::string_view responseSchema)
    {
        if (responseSchema.empty())
        {
            return [](TResult, const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
            { return JsonDocument{}; };
        }

        if constexpr (IsJsonEncodable<TResult>)
        {
            return [](TResult result, const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
            { return toJsonDocument(result); };
        }

        return {};
    }

    template <typename TMessage> [[nodiscard]] const OwnedHandlerRegistration* findTypedRegistration() const
    {
        const auto* registration = registry_.findRegistration(TMessage::MessageId);
        if (registration == nullptr || !registration->invokeTyped)
        {
            return nullptr;
        }

        if (registration->messageTypeToken != typeToken<TMessage>())
        {
            return nullptr;
        }

        return registration;
    }

    [[nodiscard]] static MessageContext makeEnvelopeMessageContext(JsonObjectConst requestEnvelope,
                                                                   std::string_view source,
                                                                   std::optional<uint32_t> correlationId,
                                                                   std::optional<uint32_t> timestampMs)
    {
        MessageContext context = makeMessageContext(source, correlationId, timestampMs);

        if (!requestEnvelope.isNull() && requestEnvelope["timestampMs"].is<uint32_t>())
        {
            context.timestampMs = requestEnvelope["timestampMs"].as<uint32_t>();
        }

        if (!requestEnvelope.isNull() && requestEnvelope["correlationId"].is<uint32_t>())
        {
            context.correlationId = requestEnvelope["correlationId"].as<uint32_t>();
        }

        return context;
    }

    [[nodiscard]] static JsonDocument makeErrorResponseDocument(std::string_view messageId,
                                                                const std::vector<MessageDispatchError>& errors)
    {
        const MessageDispatchError primaryError =
            errors.empty() ? MessageDispatchError::failed(0, "MSG_DISPATCH_FAILED", "Message dispatch failed")
                           : errors.front();
        JsonDocument responseDocument;
        JsonObject json = responseDocument.to<JsonObject>();
        json["messageId"] = messageId.data();
        json["ok"] = false;
        json["code"] = primaryError.code.c_str();
        json["message"] = primaryError.message.c_str();
        json["correlationId"] = primaryError.correlationId;

        if (!errors.empty())
        {
            JsonArray errorArray = json["errors"].to<JsonArray>();
            for (const auto& error : errors)
            {
                JsonObject errorJson = errorArray.add<JsonObject>();
                errorJson["code"] = error.code.c_str();
                errorJson["message"] = error.message.c_str();
                errorJson["correlationId"] = error.correlationId;
            }
        }

        return responseDocument;
    }

    [[nodiscard]] static JsonDocument
    makeSuccessResponseDocument(std::string_view messageId, const MessageContext& context, JsonDocument payloadDocument)
    {
        JsonDocument responseDocument;
        JsonObject json = responseDocument.to<JsonObject>();
        json["messageId"] = messageId.data();
        json["ok"] = true;
        json["code"] = "MSG_OK";
        json["message"] = "Message handled";
        json["correlationId"] = context.correlationId;

        const JsonVariantConst payload = payloadDocument.as<JsonVariantConst>();
        if (!payload.isNull())
        {
            json["payload"] = payload;
        }

        return responseDocument;
    }

    OwnedMessageRegistry<OwnedHandlerRegistration> registry_;
};

} // namespace PicoLED