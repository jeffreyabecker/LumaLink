#pragma once

#include <string_view>
#include <utility>

#include "msgbus/MessageBus.h"
#include "msgbus/system/SystemControlMessages.h"

namespace PicoLED::MsgBus::System
{

namespace Detail
{

[[nodiscard]] inline std::optional<MessageDispatchError>
validateSystemGlobalLightStatePayload(const JsonObjectConst& json)
{
    static constexpr std::array<std::string_view, 2> AllowedStates = {"on", "off"};
    static constexpr std::array<std::string_view, 1> AllowedFields = {"state"};

    ValidationBuilder validation;
    validation.requireStringEnum(json, "state", AllowedStates)
        .requireOnlyFields(json, AllowedFields, "Global light state does not accept extra payload fields");

    return validation.firstError();
}

[[nodiscard]] inline MessageDispatchResult<SystemMutationResponse>
handlePostSystemRebootMessage(PostSystemRebootMessage&& message, const MessageContext& context)
{
    (void)message;
    (void)context;

    return SystemMutationResponse{
        .schemaVersion = 1,
        .stateVersion = 0,
        .previousStateVersion = 0,
    };
}

[[nodiscard]] inline MessageDispatchResult<SystemGlobalLightState>
handlePostSystemGlobalLightStateMessage(PostSystemGlobalLightStateMessage&& message, const MessageContext& context)
{
    (void)message;
    (void)context;
    return SystemGlobalLightState{.state = "off"};
}
static constexpr std::string_view SystemControlOwner = "SystemControl";
} // namespace Detail

[[nodiscard]] inline bool registerSystemControlMessages(MessageBus& messageBus)
{
    return messageBus.registerHandler(
               Detail::SystemControlOwner,
               HandlerRegistration<PostSystemRebootMessage>{
                   .messageId = PostSystemRebootMessage::MessageId,
                   .messageSchema = {},
                   .responseSchema = SystemMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PostSystemRebootMessage::MessageId, {Control::makeHttpPostTransportBinding("/system/reboot")},
                       true),
                   .invoke = [](PostSystemRebootMessage&& message,
                                const MessageContext& context) -> MessageDispatchResult<PostSystemRebootMessage::Result>
                   { return Detail::handlePostSystemRebootMessage(std::move(message), context); },
                   .deserializePayload = {},
                   .serializeResult = [](SystemMutationResponse response,
                                         const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
                   { return serializeSystemMutationResponse(response); },
               }) &&
           messageBus.registerHandler(
               Detail::SystemControlOwner,
               HandlerRegistration<PostSystemGlobalLightStateMessage>{
                   .messageId = PostSystemGlobalLightStateMessage::MessageId,
                   .messageSchema = PostSystemGlobalLightStateMessage::JsonSchema,
                   .responseSchema = SystemGlobalLightStateJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PostSystemGlobalLightStateMessage::MessageId,
                       {Control::makeHttpPostTransportBinding("/system/global-light-state")}, true),
                   .invoke = [](PostSystemGlobalLightStateMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<PostSystemGlobalLightStateMessage::Result>
                   { return Detail::handlePostSystemGlobalLightStateMessage(std::move(message), context); },
                   .deserializePayload = [](JsonObjectConst payload, const MessageContext&)
                       -> std::expected<PostSystemGlobalLightStateMessage, MessageDispatchError>
                   {
                       if (auto validation = Detail::validateSystemGlobalLightStatePayload(payload);
                           validation.has_value())
                       {
                           return std::unexpected(std::move(*validation));
                       }

                       return PostSystemGlobalLightStateMessage{};
                   },
                   .serializeResult = [](SystemGlobalLightState state,
                                         const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
                   { return serializeSystemGlobalLightState(state); },
               });
}

} // namespace PicoLED::MsgBus::System

namespace PicoLED
{

[[nodiscard]] inline bool registerSystemControlMessages(MessageBus& messageBus)
{
    return MsgBus::System::registerSystemControlMessages(messageBus);
}

} // namespace PicoLED