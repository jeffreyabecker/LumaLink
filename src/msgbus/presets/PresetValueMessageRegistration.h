#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "kernel/PresetValueStore.h"
#include "msgbus/MessageBus.h"
#include "msgbus/presets/PresetValueMessages.h"

namespace PicoLED::MsgBus::Presets
{

namespace Detail
{

static constexpr std::string_view PresetValueOwner = "Presets";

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

[[nodiscard]] inline std::expected<SetPresetValueMessage, MessageDispatchError>
parseSetPresetValueMessage(const JsonObjectConst& json, const MessageContext&)
{
    ValidationBuilder validation;
    validation.requireStringNotEmpty(json, "key")
        .requireObjectField(json, "value", "Field 'value' must be a JSON object");
    if (const auto error = validation.firstError(); error.has_value())
    {
        return std::unexpected(*error);
    }

    if (const auto error = validatePresetKeyField("key", json); error.has_value())
    {
        return std::unexpected(*error);
    }

    const JsonObjectConst valueObject = json["value"].as<JsonObjectConst>();
    std::vector<char> buffer(measureJson(valueObject) + 1, '\0');
    const std::size_t bytesWritten = serializeJson(valueObject, buffer.data(), buffer.size());
    if (bytesWritten > PresetValueStore::MaxValueBytes)
    {
        return std::unexpected(MessageDispatchError::failed(0, std::string(MessagePayloadInvalidCode),
                                                            "Preset value exceeds the maximum supported size"));
    }

    return SetPresetValueMessage{
        .key = json["key"] | "",
        .valueJson = std::string(buffer.data(), bytesWritten),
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
    (void)message;

    if (!presetValueStore.ready())
    {
        return std::unexpected(std::vector{MessageDispatchError::failed(
            context.correlationId, "PRESET_STORE_UNAVAILABLE", "Preset value store is not initialized")});
    }

    return PresetKeysSnapshot{
        .schemaVersion = 1,
        .stateVersion = presetValueStore.stateVersion(),
        .keys = presetValueStore.keys(),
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

    const auto valueJson = presetValueStore.getValueJson(message.presetKey);
    return PresetValueSnapshot{
        .schemaVersion = 1,
        .stateVersion = presetValueStore.stateVersion(),
        .key = std::move(message.presetKey),
        .found = valueJson.has_value(),
        .valueJson = valueJson.value_or(std::string{}),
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

    if (!presetValueStore.setValueJson(message.key, message.valueJson))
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
                   .messageSchema = {},
                   .responseSchema = PresetKeysSnapshot::JsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       GetPresetKeysMessage::MessageId, {Control::makeHttpGetTransportBinding("/presets/keys")}),
                   .invoke = [&presetValueStore](GetPresetKeysMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<PresetKeysSnapshot>
                   { return Detail::handleGetPresetKeysMessage(presetValueStore, std::move(message), context); },
                   .deserializePayload = [](JsonObjectConst, const MessageContext&)
                       -> std::expected<GetPresetKeysMessage, MessageDispatchError> { return GetPresetKeysMessage{}; },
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
                           "/presets/value",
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
                       SetPresetValueMessage::MessageId, {Control::makeHttpPutTransportBinding("/presets/value")}),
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
                       {Control::makeHttpDeleteTransportBinding("/presets/value")}),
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