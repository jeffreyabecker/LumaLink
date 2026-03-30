#pragma once

#include <algorithm>
#include <atomic>
#include <concepts>
#include <cstdint>
#include <functional>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "expected.hpp"
#include "msgbus/MessageBusTypes.h"
#include "msgbus/control/ControlCatalogMessages.h"
#include "util/Json.h"
#include "util/Time.h"

namespace PicoLED::MsgBus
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
    std::vector<Control::TransportBindingDescriptor> transportBindings{};
    std::function<MessageDispatchResult<TResult>(TMessage&&, const MessageContext&)> invoke;
    std::function<std::expected<TMessage, MessageDispatchError>(JsonObjectConst, const MessageContext&)>
        deserializePayload;
    std::function<std::expected<JsonDocument, MessageDispatchError>(TResult, const MessageContext&)> serializeResult;
};

struct MessageRegistrationDescriptor
{
    std::string messageId;
    std::string messageSchema;
    std::string responseSchema;
    std::vector<Control::TransportBindingDescriptor> transportBindings;
};

class MessageBus
{
  public:
        MessageBus() = default;

    [[nodiscard]] bool hasHandler(std::string_view messageId) const
    {
                return messageId == builtInControlCatalogDescriptor_.messageId || findRegistration(messageId) != nullptr;
    }

    template <typename TMessage>
        requires requires {
            { TMessage::MessageId } -> std::convertible_to<std::string_view>;
            typename TMessage::Result;
        }
    [[nodiscard]] bool hasHandler() const
    {
        if constexpr (std::same_as<TMessage, Control::GetControlCatalogMessage>)
        {
            return true;
        }

        return findRegistration(TMessage::MessageId) != nullptr;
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

        OwnedHandlerRegistration ownedRegistration;
        ownedRegistration.messageId = std::string(registration.messageId);
        ownedRegistration.messageSchema = std::string(registration.messageSchema);
        ownedRegistration.responseSchema = std::string(registration.responseSchema);
        ownedRegistration.transportBindings =
            resolveTransportBindings(registration.messageId, std::move(registration.transportBindings));
        ownedRegistration.owner = owner;
        ownedRegistration.messageTypeToken = typeToken<TMessage>();
        ownedRegistration.invokeTyped = [invokeTyped =
                                             std::move(invokeTyped)](void* message, const MessageContext& context,
                                                                     void* result) -> MessageDispatchResult<bool>
        {
            auto invoked = invokeTyped(std::move(*static_cast<TMessage*>(message)), context);
            if (!invoked.has_value())
            {
                return std::unexpected(normalizeMessageDispatchErrors(std::move(invoked.error()), context));
            }

            *static_cast<TResult*>(result) = std::move(invoked.value());
            return true;
        };
        ownedRegistration.dispatchPayload =
            [deserializePayload = std::move(deserializePayload), invokeFromJson = std::move(invokeFromJson),
             serializeResult = std::move(serializeResult), responseSchema = registration.responseSchema](
                JsonObjectConst payload, const MessageContext& context) -> MessageDispatchResult<JsonDocument>
        {
            auto decoded = deserializePayload(payload, context);
            if (!decoded.has_value())
            {
                return std::unexpected(std::vector{normalizeMessageDispatchError(
                    std::move(decoded.error()), context, MessagePayloadInvalidCode, MessagePayloadInvalidText)});
            }

            auto invoked = invokeFromJson(std::move(decoded.value()), context);
            if (!invoked.has_value())
            {
                return std::unexpected(normalizeMessageDispatchErrors(std::move(invoked.error()), context));
            }

            auto serialized = serializeResult(std::move(invoked.value()), context);
            if (!serialized.has_value())
            {
                return std::unexpected(std::vector{normalizeMessageDispatchError(
                    std::move(serialized.error()), context, MessageResponseInvalidCode, MessageResponseInvalidText)});
            }

            if (responseSchema.empty() && !serialized.value().template as<JsonVariantConst>().isNull())
            {
                return std::unexpected(std::vector{normalizeMessageDispatchError(
                    MessageDispatchError::failed(0, std::string(MessageResponseInvalidCode),
                                                 "Message response must be empty when no response schema is declared"),
                    context, MessageResponseInvalidCode, MessageResponseInvalidText)});
            }

            return std::move(serialized.value());
        };

        return registerOwnedHandler(std::move(ownedRegistration));
    }

    template <typename TMessage>
        requires requires {
            { TMessage::MessageId } -> std::convertible_to<std::string_view>;
            typename TMessage::Result;
        }
    [[nodiscard]] MessageDispatchResult<typename TMessage::Result>
    dispatch(std::string_view messageId, const TMessage& message, std::string_view source,
             std::optional<uint32_t> correlationId = std::nullopt,
             std::optional<uint32_t> timestampMs = std::nullopt) const
    {
        return dispatchWithContext(resolveTypedMessageId<TMessage>(messageId), message,
                                   makeMessageContext(source, correlationId, timestampMs));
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
        return dispatch({}, message, source, correlationId, timestampMs);
    }

    [[nodiscard]] JsonDocument dispatchToJsonDocument(std::string_view messageId, JsonObjectConst requestEnvelope,
                                                      std::string_view source,
                                                      std::optional<uint32_t> correlationId = std::nullopt,
                                                      std::optional<uint32_t> timestampMs = std::nullopt) const
    {
        const MessageContext context = makeEnvelopeMessageContext(requestEnvelope, source, correlationId, timestampMs);
        const std::string_view requestMessageId = resolveEnvelopeMessageId(messageId, requestEnvelope);

        if (requestEnvelope.isNull())
        {
            return makeErrorResponseDocument({},
                                             std::vector{normalizeMessageDispatchError(
                                                 MessageDispatchError::failed(0, std::string(MessageRequestInvalidCode),
                                                                              "Request body must be a JSON object"),
                                                 context, MessageRequestInvalidCode, MessageRequestInvalidText)});
        }

        if (requestMessageId.empty())
        {
            return makeErrorResponseDocument(
                {}, std::vector{normalizeMessageDispatchError(
                        MessageDispatchError::failed(0, std::string(MessageRequestInvalidCode),
                                                     "Request field 'messageId' must be a string"),
                        context, MessageRequestInvalidCode, MessageRequestInvalidText)});
        }

        if (const auto builtInPayload = dispatchBuiltInPayload(requestMessageId, requestEnvelope, context);
            builtInPayload.has_value())
        {
            if (!builtInPayload->has_value())
            {
                return makeErrorResponseDocument(requestMessageId, builtInPayload->error());
            }

            return makeSuccessResponseDocument(requestMessageId, context, builtInPayload->value());
        }

        const auto* registration = findRegistration(requestMessageId);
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
                                              0, std::string(MessageRequestInvalidCode),
                                              "Request field 'payload' is required when a message schema is declared"),
                                          context, MessageRequestInvalidCode, MessageRequestInvalidText)});
            }

            if (!requestEnvelope["payload"].is<JsonObjectConst>())
            {
                return makeErrorResponseDocument(
                    requestMessageId, std::vector{normalizeMessageDispatchError(
                                          MessageDispatchError::failed(0, std::string(MessageRequestInvalidCode),
                                                                       "Request field 'payload' must be a JSON object"),
                                          context, MessageRequestInvalidCode, MessageRequestInvalidText)});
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

    [[nodiscard]] JsonDocument dispatchToJsonDocument(JsonObjectConst requestEnvelope, std::string_view source,
                                                      std::optional<uint32_t> correlationId = std::nullopt,
                                                      std::optional<uint32_t> timestampMs = std::nullopt) const
    {
        return dispatchToJsonDocument({}, requestEnvelope, source, correlationId, timestampMs);
    }

    void unregisterOwner(std::string_view owner)
    {
        const std::size_t originalSize = registrations_.size();

        registrations_.erase(std::remove_if(registrations_.begin(), registrations_.end(),
                                            [owner](const OwnedHandlerRegistration& registration)
                                            { return registration.owner == owner; }),
                             registrations_.end());

        if (registrations_.size() != originalSize)
        {
            registrationVersion_ += 1;
            rebuildRegistrationDescriptors();
        }
    }

    [[nodiscard]] auto registeredMessagesForOwner(std::string_view owner) const
    {
        return registrations_ |
               std::views::filter([ownerKey = std::string(owner)](const OwnedHandlerRegistration& registration)
                                  { return registration.owner == ownerKey; }) |
               std::views::transform([](const OwnedHandlerRegistration& registration) -> std::string_view
                                     { return std::string_view(registration.messageId); });
    }

    [[nodiscard]] std::span<const MessageRegistrationDescriptor> registeredMessages() const
    {
        return registrationDescriptors_;
    }

    [[nodiscard]] bool appendTransportBindings(std::string_view messageId,
                                              std::span<const Control::TransportBindingDescriptor> bindings)
    {
        if (bindings.empty())
        {
            return hasHandler(messageId);
        }

        MessageRegistrationDescriptor* descriptor = findMutableRegistrationDescriptor(messageId);
        if (descriptor == nullptr)
        {
            return false;
        }

        bool changed = false;
        for (const Control::TransportBindingDescriptor& binding : bindings)
        {
            if (hasTransportBinding(descriptor->transportBindings, binding))
            {
                continue;
            }

            descriptor->transportBindings.push_back(binding);
            changed = true;
        }

        if (!changed)
        {
            return true;
        }

        registrationVersion_ += 1;
        rebuildRegistrationDescriptors();
        return true;
    }

    [[nodiscard]] uint32_t registrationVersion() const { return registrationVersion_; }

    [[nodiscard]] std::size_t handlerCount() const { return registrations_.size(); }

  private:
    template <typename TMessage>
        requires requires {
            { TMessage::MessageId } -> std::convertible_to<std::string_view>;
            typename TMessage::Result;
        }
    [[nodiscard]] MessageDispatchResult<typename TMessage::Result>
    dispatchWithContext(std::string_view messageId, TMessage message, const MessageContext& context) const
    {
        if constexpr (std::same_as<TMessage, Control::GetControlCatalogMessage>)
        {
            if (messageId == builtInControlCatalogDescriptor_.messageId)
            {
                (void)message;
                return controlCatalogSnapshot();
            }
        }

        auto* registration = findTypedRegistration<TMessage>(messageId);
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

    template <typename TMessage>
        requires requires {
            { TMessage::MessageId } -> std::convertible_to<std::string_view>;
            typename TMessage::Result;
        }
    [[nodiscard]] static std::string_view resolveTypedMessageId(std::string_view messageId)
    {
        if (!messageId.empty())
        {
            return messageId;
        }

        return TMessage::MessageId;
    }

    [[nodiscard]] Control::ControlCatalogSnapshot controlCatalogSnapshot() const
    {
        Control::ControlCatalogSnapshot snapshot;
        snapshot.registrationVersion = registrationVersion_;

        for (const MessageRegistrationDescriptor& registration : registrationDescriptors_)
        {
            snapshot.messages.push_back(Control::ControlCatalogEntry{
                .messageId = registration.messageId,
                .requestSchema = registration.messageSchema,
                .responseSchema = registration.responseSchema,
                .transportBindings = registration.transportBindings,
            });
        }

        return snapshot;
    }

    template <typename T> [[nodiscard]] static const void* typeToken()
    {
        static constexpr int Token = 0;
        return &Token;
    }

    struct OwnedHandlerRegistration : MessageRegistrationDescriptor
    {
        std::string owner;
        const void* messageTypeToken = nullptr;
        std::function<MessageDispatchResult<bool>(void*, const MessageContext&, void*)> invokeTyped;
        std::function<MessageDispatchResult<JsonDocument>(JsonObjectConst, const MessageContext&)> dispatchPayload;
    };

    [[nodiscard]] bool registerOwnedHandler(OwnedHandlerRegistration registration)
    {
        if (findRegistration(registration.messageId) != nullptr)
        {
            return false;
        }

        const auto insertPosition =
            std::lower_bound(registrations_.begin(), registrations_.end(), registration.messageId,
                             [](const OwnedHandlerRegistration& existing, const std::string_view messageId)
                             { return existing.messageId < messageId; });

        registrations_.insert(insertPosition, std::move(registration));
        registrationVersion_ += 1;
        rebuildRegistrationDescriptors();
        return true;
    }

    void rebuildRegistrationDescriptors()
    {
        registrationDescriptors_.clear();
        registrationDescriptors_.reserve(registrations_.size() + 1);

        registrationDescriptors_.push_back(builtInControlCatalogDescriptor_);

        for (const OwnedHandlerRegistration& registration : registrations_)
        {
            registrationDescriptors_.push_back(MessageRegistrationDescriptor{
                .messageId = registration.messageId,
                .messageSchema = registration.messageSchema,
                .responseSchema = registration.responseSchema,
                .transportBindings = registration.transportBindings,
            });
        }

        std::sort(registrationDescriptors_.begin(), registrationDescriptors_.end(),
                  [](const MessageRegistrationDescriptor& left, const MessageRegistrationDescriptor& right)
                  { return left.messageId < right.messageId; });
    }

    template <typename TMessage>
    [[nodiscard]] static std::function<std::expected<TMessage, MessageDispatchError>(JsonObjectConst,
                                                                                     const MessageContext&)>
    makeDefaultDeserializePayload(std::string_view messageSchema)
    {
        if constexpr (IsJsonDecodable<TMessage>)
        {
            return [](JsonObjectConst payload, const MessageContext&) -> std::expected<TMessage, MessageDispatchError>
            {
                if (const auto validation = validateJsonObject<TMessage>(payload); !validation.ok)
                {
                    return std::unexpected(MessageDispatchError::failed(
                        0,
                        validation.code.empty() ? std::string(MessagePayloadInvalidCode) : std::move(validation.code),
                        validation.message.empty() ? std::string(MessagePayloadInvalidText)
                                                   : std::move(validation.message)));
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

    template <typename TMessage>
    [[nodiscard]] const OwnedHandlerRegistration* findTypedRegistration(std::string_view messageId) const
    {
        const auto* registration = findRegistration(messageId);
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

    [[nodiscard]] static std::string_view resolveEnvelopeMessageId(std::string_view messageId,
                                                                   JsonObjectConst requestEnvelope)
    {
        if (!messageId.empty())
        {
            return messageId;
        }

        if (!requestEnvelope.isNull() && requestEnvelope["messageId"].is<const char*>())
        {
            return requestEnvelope["messageId"] | "";
        }

        return {};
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

    [[nodiscard]] static uint32_t nextMessageCorrelationId()
    {
        static std::atomic<uint32_t> nextId{1};
        return nextId.fetch_add(1, std::memory_order_relaxed);
    }

    [[nodiscard]] static MessageContext makeMessageContext(std::string_view source,
                                                           std::optional<uint32_t> correlationId = std::nullopt,
                                                           std::optional<uint32_t> timestampMs = std::nullopt)
    {
        return MessageContext{
            .source = source,
            .correlationId = correlationId.value_or(nextMessageCorrelationId()),
            .timestampMs = timestampMs.value_or(currentTimeMs()),
        };
    }

    [[nodiscard]] static std::vector<MessageDispatchError>
    normalizeMessageDispatchErrors(std::vector<MessageDispatchError> errors, const MessageContext& context,
                                   std::string_view defaultCode = MessageDispatchFailedCode,
                                   std::string_view defaultMessage = MessageDispatchFailedText)
    {
        if (errors.empty())
        {
            errors.push_back(MessageDispatchError{
                .code = std::string(defaultCode),
                .message = std::string(defaultMessage),
                .correlationId = context.correlationId,
            });

            return errors;
        }

        for (auto& error : errors)
        {
            error.correlationId = context.correlationId;

            if (error.code.empty())
            {
                error.code = defaultCode;
            }

            if (error.message.empty())
            {
                error.message = defaultMessage;
            }
        }

        return errors;
    }

    [[nodiscard]] static MessageDispatchError
    normalizeMessageDispatchError(MessageDispatchError error, const MessageContext& context,
                                  std::string_view defaultCode = MessageDispatchFailedCode,
                                  std::string_view defaultMessage = MessageDispatchFailedText)
    {
        error.correlationId = context.correlationId;

        if (error.code.empty())
        {
            error.code = defaultCode;
        }

        if (error.message.empty())
        {
            error.message = defaultMessage;
        }

        return error;
    }

    [[nodiscard]] std::optional<MessageDispatchResult<JsonDocument>>
    dispatchBuiltInPayload(std::string_view requestMessageId, JsonObjectConst requestEnvelope,
                           const MessageContext& context) const
    {
        if (requestMessageId != builtInControlCatalogDescriptor_.messageId)
        {
            return std::nullopt;
        }

        JsonObjectConst payload = requestEnvelope["payload"].as<JsonObjectConst>();
        if (!requestEnvelope["payload"].isNull() && payload.isNull())
        {
            return std::unexpected(std::vector{normalizeMessageDispatchError(
                MessageDispatchError::failed(0, std::string(MessageRequestInvalidCode),
                                             "Request field 'payload' must be a JSON object"),
                context, MessageRequestInvalidCode, MessageRequestInvalidText)});
        }

        return Control::serializeControlCatalogSnapshot(controlCatalogSnapshot());
    }

    [[nodiscard]] static MessageRegistrationDescriptor makeBuiltInControlCatalogDescriptor()
    {
        return MessageRegistrationDescriptor{
            .messageId = std::string(Control::GetControlCatalogMessage::MessageId),
            .messageSchema = std::string(Control::GetControlCatalogMessage::JsonSchema),
            .responseSchema = std::string(Control::ControlCatalogSnapshot::JsonSchema),
            .transportBindings = {},
        };
    }

    [[nodiscard]] static std::vector<Control::TransportBindingDescriptor>
    resolveTransportBindings(std::string_view messageId, std::vector<Control::TransportBindingDescriptor> bindings)
    {
        (void)messageId;
        return bindings;
    }

    [[nodiscard]] static JsonDocument makeErrorResponseDocument(std::string_view messageId,
                                                                const std::vector<MessageDispatchError>& errors)
    {
        const MessageDispatchError primaryError =
            errors.empty() ? MessageDispatchError::failed(0, std::string(MessageDispatchFailedCode),
                                                          std::string(MessageDispatchFailedText))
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
        json["code"] = MessageOkCode.data();
        json["message"] = MessageHandledText.data();
        json["correlationId"] = context.correlationId;

        const JsonVariantConst payload = payloadDocument.as<JsonVariantConst>();
        if (!payload.isNull())
        {
            json["payload"] = payload;
        }

        return responseDocument;
    }

    [[nodiscard]] static bool hasTransportBinding(
        const std::vector<Control::TransportBindingDescriptor>& bindings,
        const Control::TransportBindingDescriptor& candidate)
    {
        return std::ranges::any_of(bindings, [&candidate](const Control::TransportBindingDescriptor& binding)
                                   { return binding == candidate; });
    }

    [[nodiscard]] MessageRegistrationDescriptor* findMutableRegistrationDescriptor(std::string_view messageId)
    {
        if (messageId == builtInControlCatalogDescriptor_.messageId)
        {
            return &builtInControlCatalogDescriptor_;
        }

        return findRegistration(messageId);
    }

    [[nodiscard]] OwnedHandlerRegistration* findRegistration(std::string_view messageId)
    {
        for (OwnedHandlerRegistration& registration : registrations_)
        {
            if (registration.messageId == messageId)
            {
                return &registration;
            }
        }

        return nullptr;
    }

    [[nodiscard]] const OwnedHandlerRegistration* findRegistration(std::string_view messageId) const
    {
        for (const OwnedHandlerRegistration& registration : registrations_)
        {
            if (registration.messageId == messageId)
            {
                return &registration;
            }
        }

        return nullptr;
    }

    MessageRegistrationDescriptor builtInControlCatalogDescriptor_ = makeBuiltInControlCatalogDescriptor();
    std::vector<OwnedHandlerRegistration> registrations_;
    std::vector<MessageRegistrationDescriptor> registrationDescriptors_{builtInControlCatalogDescriptor_};
    uint32_t registrationVersion_ = 0;
};

} // namespace PicoLED::MsgBus

namespace PicoLED
{

using MessageBus = MsgBus::MessageBus;

} // namespace PicoLED