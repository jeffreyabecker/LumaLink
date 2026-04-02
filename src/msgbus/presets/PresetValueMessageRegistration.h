#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "expected.hpp"
#include "kernel/PresetValueStore.h"
#include "msgbus/MessageBus.h"
#include "msgbus/presets/PresetValueMessages.h"

namespace PicoLED::MsgBus::Presets
{

namespace Detail
{

static constexpr std::string_view PresetValueOwner = "Presets";

[[nodiscard]] inline std::optional<MessageDispatchError> validatePresetKeyPrefixField(const char* fieldName,
                                                                                      const JsonObjectConst& json)
{
    if (!json[fieldName].is<const char*>())
    {
        return MessageDispatchError::failed(0, std::string(MessagePayloadInvalidCode),
                                            std::string("Field '") + fieldName + "' must be a string");
    }

    const std::string_view prefix = json[fieldName] | "";
    if (prefix.size() > PresetValueStore::MaxKeyLength)
    {
        return MessageDispatchError::failed(0, std::string(MessagePayloadInvalidCode),
                                            "Preset key filter exceeds the maximum length");
    }

    if (!prefix.empty() && (prefix.front() == '/' || prefix.front() == '\\'))
    {
        return MessageDispatchError::failed(0, std::string(MessagePayloadInvalidCode),
                                            "Preset key filter must not begin with a path separator");
    }

    std::size_t segmentStart = 0;
    while (segmentStart < prefix.size())
    {
        const std::size_t separatorIndex = prefix.find('/', segmentStart);
        const std::size_t segmentEnd = separatorIndex == std::string_view::npos ? prefix.size() : separatorIndex;
        const std::string_view segment = prefix.substr(segmentStart, segmentEnd - segmentStart);

        if (segment.empty())
        {
            if (separatorIndex == std::string_view::npos)
            {
                break;
            }

            return MessageDispatchError::failed(0, std::string(MessagePayloadInvalidCode),
                                                "Preset key filter must not contain empty path segments");
        }

        if (segment == "." || segment == "..")
        {
            return MessageDispatchError::failed(0, std::string(MessagePayloadInvalidCode),
                                                "Preset key filter must not contain '.' or '..' segments");
        }

        for (const char character : segment)
        {
            if (!PresetValueStore::validateKey(std::string(segment)).has_value())
            {
                break;
            }

            if (!((character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
                  (character >= '0' && character <= '9') || character == '.' || character == '_' || character == '-'))
            {
                return MessageDispatchError::failed(0, std::string(MessagePayloadInvalidCode),
                                                    "Preset key filter contains unsupported characters");
            }
        }

        if (separatorIndex == std::string_view::npos)
        {
            break;
        }

        segmentStart = separatorIndex + 1;
    }

    return std::nullopt;
}

[[nodiscard]] inline std::optional<MessageDispatchError> validatePresetKeyField(const char* fieldName,
                                                                                const JsonObjectConst& json)
{
    ValidationBuilder validation;
    validation.requireStringNotEmpty(json, fieldName);
    if (const auto error = validation.firstError(); error.has_value())
    {
        return error;
    }

    const std::string_view key = json[fieldName] | "";
    if (const auto keyError = PresetValueStore::validateKey(key); keyError.has_value())
    {
        return MessageDispatchError::failed(0, std::string(MessagePayloadInvalidCode), *keyError);
    }

    return std::nullopt;
}

[[nodiscard]] inline std::expected<GetPresetValueMessage, MessageDispatchError>
parseGetPresetValueMessage(const JsonObjectConst& json, const MessageContext&)
{
    if (const auto error = validatePresetKeyField("presetKey", json); error.has_value())
    {
        return std::unexpected(*error);
    }

    return GetPresetValueMessage{.presetKey = json["presetKey"] | ""};
}

[[nodiscard]] inline std::expected<GetPresetKeysMessage, MessageDispatchError>
parseGetPresetKeysMessage(const JsonObjectConst& json, const MessageContext&)
{
    if (!json["startsWith"].isUnbound() && !json["startsWith"].isNull())
    {
        if (const auto error = validatePresetKeyPrefixField("startsWith", json); error.has_value())
        {
            return std::unexpected(*error);
        }
    }

    return GetPresetKeysMessage{.startsWith = json["startsWith"] | ""};
}

[[nodiscard]] inline std::expected<SetPresetValueMessage, MessageDispatchError>
parseSetPresetValueMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringNotEmpty(json, "key").requireStringNotEmpty(json, "value");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return std::unexpected(*error);
    }

    if (const auto error = validatePresetKeyField("key", json); error.has_value())
    {
        return std::unexpected(*error);
    }

    const std::string_view value = json["value"] | "";
    if (value.size() > PresetValueStore::MaxValueBytes)
    {
        return std::unexpected(MessageDispatchError::failed(0, std::string(MessagePayloadInvalidCode),
                                                            "Preset value exceeds the maximum supported size"));
    }

    return SetPresetValueMessage{
        .key = json["key"] | "",
        .value = std::string(value),
    };
}

[[nodiscard]] inline std::expected<RemovePresetValueMessage, MessageDispatchError>
parseRemovePresetValueMessage(const JsonObjectConst& json, const MessageContext&)
{
    if (const auto error = validatePresetKeyField("key", json); error.has_value())
    {
        return std::unexpected(*error);
    }

    return RemovePresetValueMessage{.key = json["key"] | ""};
}

[[nodiscard]] inline MessageDispatchResult<PresetKeysSnapshot>
handleGetPresetKeysMessage(const PresetValueStore& presetValueStore, GetPresetKeysMessage&& message,
                           const MessageContext& context)
{
    if (!presetValueStore.ready())
    {
        return std::unexpected(std::vector{MessageDispatchError::failed(
            context.correlationId, "PRESET_STORE_UNAVAILABLE", "Preset value store is not initialized")});
    }

    return PresetKeysSnapshot{
        .schemaVersion = 1,
        .stateVersion = presetValueStore.stateVersion(),
        .keys = presetValueStore.keys(message.startsWith),
    };
}

[[nodiscard]] inline MessageDispatchResult<PresetValueSnapshot>
handleGetPresetValueMessage(const PresetValueStore& presetValueStore, GetPresetValueMessage&& message,
                            const MessageContext& context)
{
    if (!presetValueStore.ready())
    {
        return std::unexpected(std::vector{MessageDispatchError::failed(
            context.correlationId, "PRESET_STORE_UNAVAILABLE", "Preset value store is not initialized")});
    }

    const auto value = presetValueStore.getValue(message.presetKey);
    return PresetValueSnapshot{
        .schemaVersion = 1,
        .stateVersion = presetValueStore.stateVersion(),
        .key = std::move(message.presetKey),
        .found = value.has_value(),
        .value = value.value_or(std::string{}),
    };
}

[[nodiscard]] inline MessageDispatchResult<PresetMutationResponse>
handleSetPresetValueMessage(PresetValueStore& presetValueStore, SetPresetValueMessage&& message,
                            const MessageContext& context)
{
    if (!presetValueStore.ready())
    {
        return std::unexpected(std::vector{MessageDispatchError::failed(
            context.correlationId, "PRESET_STORE_UNAVAILABLE", "Preset value store is not initialized")});
    }

    if (!presetValueStore.setValue(message.key, message.value))
    {
        return std::unexpected(std::vector{MessageDispatchError::failed(
            context.correlationId, "PRESET_STORE_WRITE_FAILED", "Preset value could not be persisted")});
    }

    return PresetMutationResponse{
        .schemaVersion = 1,
        .stateVersion = presetValueStore.stateVersion(),
        .key = std::move(message.key),
    };
}

[[nodiscard]] inline MessageDispatchResult<PresetMutationResponse>
handleRemovePresetValueMessage(PresetValueStore& presetValueStore, RemovePresetValueMessage&& message,
                               const MessageContext& context)
{
    if (!presetValueStore.ready())
    {
        return std::unexpected(std::vector{MessageDispatchError::failed(
            context.correlationId, "PRESET_STORE_UNAVAILABLE", "Preset value store is not initialized")});
    }

    if (!presetValueStore.removeValue(message.key))
    {
        return std::unexpected(std::vector{MessageDispatchError::failed(
            context.correlationId, "PRESET_STORE_DELETE_FAILED", "Preset value could not be removed")});
    }

    return PresetMutationResponse{
        .schemaVersion = 1,
        .stateVersion = presetValueStore.stateVersion(),
        .key = std::move(message.key),
    };
}

} // namespace Detail

[[nodiscard]] inline bool registerPresetValueMessages(MessageBus& messageBus, PresetValueStore& presetValueStore)
{
    return messageBus.registerHandler(
               Detail::PresetValueOwner,
               HandlerRegistration<GetPresetKeysMessage>{
                   .messageId = GetPresetKeysMessage::MessageId,
                   .messageSchema = GetPresetKeysMessage::JsonSchema,
                   .responseSchema = PresetKeysSnapshot::JsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       GetPresetKeysMessage::MessageId,
                       {Control::makeHttpGetTransportBinding(
                           "/presets/keys",
                           {Control::makeTransportBindingParameter("query", "startsWith", "startsWith", false)})}),
                   .invoke = [&presetValueStore](GetPresetKeysMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<PresetKeysSnapshot>
                   { return Detail::handleGetPresetKeysMessage(presetValueStore, std::move(message), context); },
                   .deserializePayload = [](JsonObjectConst payload, const MessageContext& context)
                       -> std::expected<GetPresetKeysMessage, MessageDispatchError>
                   { return Detail::parseGetPresetKeysMessage(payload, context); },
                   .serializeResult = [](PresetKeysSnapshot snapshot,
                                         const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
                   { return serializePresetKeysSnapshot(snapshot); },
               }) &&
           messageBus.registerHandler(
               Detail::PresetValueOwner,
               HandlerRegistration<GetPresetValueMessage>{
                   .messageId = GetPresetValueMessage::MessageId,
                   .messageSchema = GetPresetValueMessage::JsonSchema,
                   .responseSchema = PresetValueSnapshot::JsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       GetPresetValueMessage::MessageId,
                       {Control::makeHttpGetTransportBinding(
                           "/presets/value/item",
                           {Control::makeTransportBindingParameter("query", "presetKey", "presetKey")})}),
                   .invoke = [&presetValueStore](GetPresetValueMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<PresetValueSnapshot>
                   { return Detail::handleGetPresetValueMessage(presetValueStore, std::move(message), context); },
                   .deserializePayload = [](JsonObjectConst payload, const MessageContext& context)
                       -> std::expected<GetPresetValueMessage, MessageDispatchError>
                   { return Detail::parseGetPresetValueMessage(payload, context); },
                   .serializeResult = [](PresetValueSnapshot snapshot,
                                         const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
                   { return serializePresetValueSnapshot(snapshot); },
               }) &&
           messageBus.registerHandler(
               Detail::PresetValueOwner,
               HandlerRegistration<SetPresetValueMessage>{
                   .messageId = SetPresetValueMessage::MessageId,
                   .messageSchema = SetPresetValueMessage::JsonSchema,
                   .responseSchema = PresetMutationResponse::JsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       SetPresetValueMessage::MessageId, {Control::makeHttpPutTransportBinding("/presets/value/set")}),
                   .invoke = [&presetValueStore](SetPresetValueMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<PresetMutationResponse>
                   { return Detail::handleSetPresetValueMessage(presetValueStore, std::move(message), context); },
                   .deserializePayload = [](JsonObjectConst payload, const MessageContext& context)
                       -> std::expected<SetPresetValueMessage, MessageDispatchError>
                   { return Detail::parseSetPresetValueMessage(payload, context); },
                   .serializeResult = [](PresetMutationResponse response,
                                         const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
                   { return serializePresetMutationResponse(response); },
               }) &&
           messageBus.registerHandler(
               Detail::PresetValueOwner,
               HandlerRegistration<RemovePresetValueMessage>{
                   .messageId = RemovePresetValueMessage::MessageId,
                   .messageSchema = RemovePresetValueMessage::JsonSchema,
                   .responseSchema = PresetMutationResponse::JsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       RemovePresetValueMessage::MessageId,
                       {Control::makeHttpDeleteTransportBinding(
                           "/presets/value/remove", {Control::makeTransportBindingParameter("query", "key", "key")})}),
                   .invoke = [&presetValueStore](RemovePresetValueMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<PresetMutationResponse>
                   { return Detail::handleRemovePresetValueMessage(presetValueStore, std::move(message), context); },
                   .deserializePayload = [](JsonObjectConst payload, const MessageContext& context)
                       -> std::expected<RemovePresetValueMessage, MessageDispatchError>
                   { return Detail::parseRemovePresetValueMessage(payload, context); },
                   .serializeResult = [](PresetMutationResponse response,
                                         const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
                   { return serializePresetMutationResponse(response); },
               });
}

} // namespace PicoLED::MsgBus::Presets

namespace PicoLED
{

[[nodiscard]] inline bool registerPresetValueMessages(MessageBus& messageBus, PresetValueStore& presetValueStore)
{
    return MsgBus::Presets::registerPresetValueMessages(messageBus, presetValueStore);
}

} // namespace PicoLED