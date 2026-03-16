#pragma once

#include <string_view>
#include <utility>

#include "msgbus/MessageBus.h"
#include "msgbus/system/SystemControlMessages.h"

namespace PicoLED
{

namespace Detail
{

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

[[nodiscard]] inline bool registerSystemControlMessages(MessageBus& messageBus,
                                                        const std::string_view owner = Detail::SystemControlOwner)
{
    return messageBus.registerHandler(
               owner,
               HandlerRegistration<PostSystemRebootMessage>{
                   .messageId = PostSystemRebootMessage::MessageId,
                   .messageSchema = {},
                   .responseSchema = SystemMutationResponseJsonSchema,
                   .invoke = [](PostSystemRebootMessage&& message,
                                const MessageContext& context) -> MessageDispatchResult<PostSystemRebootMessage::Result>
                   { return Detail::handlePostSystemRebootMessage(std::move(message), context); },
                   .deserializePayload = {},
                   .serializeResult = [](SystemMutationResponse response,
                                         const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
                   { return serializeSystemMutationResponse(response); },
               }) &&
           messageBus.registerHandler(
               owner,
               HandlerRegistration<PostSystemGlobalLightStateMessage>{
                   .messageId = PostSystemGlobalLightStateMessage::MessageId,
                   .messageSchema = PostSystemGlobalLightStateMessage::JsonSchema,
                   .responseSchema = SystemGlobalLightStateJsonSchema,
                   .invoke = [](PostSystemGlobalLightStateMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<PostSystemGlobalLightStateMessage::Result>
                   { return Detail::handlePostSystemGlobalLightStateMessage(std::move(message), context); },
                   .deserializePayload = [](JsonObjectConst payload, const MessageContext&)
                       -> std::expected<PostSystemGlobalLightStateMessage, MessageDispatchError>
                   {
                       const JsonValidationResult validation = validateSystemGlobalLightState(payload);
                       if (!validation.ok)
                       {
                           return std::unexpected(MessageDispatchError::failed(
                               0, validation.code.empty() ? std::string(MessagePayloadInvalidCode) : validation.code,
                               validation.message.empty() ? std::string(MessagePayloadInvalidText)
                                                          : validation.message));
                       }

                       return PostSystemGlobalLightStateMessage{};
                   },
                   .serializeResult = [](SystemGlobalLightState state,
                                         const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
                   { return serializeSystemGlobalLightState(state); },
               });
}

} // namespace PicoLED