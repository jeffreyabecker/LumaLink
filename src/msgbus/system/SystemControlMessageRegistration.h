#pragma once

#include <string_view>
#include <utility>

#include "kernel/RenderingManager.h"
#include "platform/IRuntimeControlSurface.h"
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

[[nodiscard]] inline std::optional<MessageDispatchError>
validateSystemGlobalBrightnessPayload(const JsonObjectConst& json)
{
    static constexpr std::array<std::string_view, 1> AllowedFields = {"brightness"};

    ValidationBuilder validation;
    validation.requireUint32Field(json, "brightness", "Payload field 'brightness' must be an integer")
        .requireOnlyFields(json, AllowedFields, "Global brightness does not accept extra payload fields");

    if (validation.failed())
    {
        return validation.firstError();
    }

    const uint32_t brightness = json["brightness"] | static_cast<uint32_t>(0u);
    if (brightness > static_cast<uint32_t>(Color::MaxComponent))
    {
        return MessageDispatchError::failed(0, std::string(MessagePayloadInvalidCode),
                                            "Payload field 'brightness' must be within the supported range");
    }

    return std::nullopt;
}

[[nodiscard]] inline SystemGlobalLightSnapshot buildSystemGlobalLightSnapshot(const RenderingManager* renderingManager)
{
    if (renderingManager == nullptr)
    {
        return SystemGlobalLightSnapshot{};
    }

    return SystemGlobalLightSnapshot{
        .schemaVersion = 1,
        .stateVersion = renderingManager->globalLightStateVersion(),
        .power = renderingManager->globalLightEnabled() ? "on" : "off",
        .brightness = static_cast<uint32_t>(renderingManager->globalBrightness()),
        .brightnessMin = 0,
        .brightnessMax = static_cast<uint32_t>(Color::MaxComponent),
        .transitionMs = std::nullopt,
    };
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

[[nodiscard]] inline MessageDispatchResult<SystemRuntimeStatus>
handleGetSystemRuntimeStatusMessage(GetSystemRuntimeStatusMessage&& message, const MessageContext& context,
                                    IRuntimeControlSurface* runtimeControl)
{
    (void)message;
    (void)context;

    if (runtimeControl == nullptr)
    {
        return SystemRuntimeStatus{};
    }

    const RuntimeControlSnapshot snapshot = runtimeControl->getRuntimeControlSnapshot();
    return SystemRuntimeStatus{
        .schemaVersion = snapshot.schemaVersion,
        .stateVersion = snapshot.stateVersion,
        .lifecycleState = snapshot.lifecycleState,
        .ready = snapshot.ready,
        .degraded = snapshot.degraded,
        .millisecondsPerTick = snapshot.millisecondsPerTick,
        .degradedReasons = snapshot.degradedReasons,
    };
}

[[nodiscard]] inline MessageDispatchResult<SystemMutationResponse>
handlePostSystemRuntimeShutdownMessage(PostSystemRuntimeShutdownMessage&& message, const MessageContext& context,
                                       IRuntimeControlSurface* runtimeControl)
{
    (void)message;

    if (runtimeControl == nullptr)
    {
        return std::unexpected(std::vector{MessageDispatchError::unsupported(context.correlationId)});
    }

    const RuntimeControlSnapshot previousSnapshot = runtimeControl->getRuntimeControlSnapshot();
    if (!runtimeControl->requestOrderlyShutdown())
    {
        return std::unexpected(std::vector{MessageDispatchError::failed(
            context.correlationId, std::string(MessageDispatchFailedCode), "Runtime shutdown request was rejected")});
    }

    const RuntimeControlSnapshot currentSnapshot = runtimeControl->getRuntimeControlSnapshot();
    return SystemMutationResponse{
        .schemaVersion = 1,
        .stateVersion = currentSnapshot.stateVersion,
        .previousStateVersion = previousSnapshot.stateVersion,
    };
}

[[nodiscard]] inline MessageDispatchResult<SystemGlobalLightState>
handlePostSystemGlobalLightStateMessage(PostSystemGlobalLightStateMessage&& message, const MessageContext& context,
                                        RenderingManager* renderingManager)
{
    if (renderingManager == nullptr)
    {
        return std::unexpected(std::vector{MessageDispatchError::unsupported(context.correlationId)});
    }

    const bool enabled = message.state != "off";
    if (!renderingManager->setGlobalLightEnabled(enabled))
    {
        return std::unexpected(std::vector{MessageDispatchError::failed(
            context.correlationId, std::string(MessageDispatchFailedCode), "Global light state update was rejected")});
    }

    return SystemGlobalLightState{.state = renderingManager->globalLightEnabled() ? "on" : "off"};
}

[[nodiscard]] inline MessageDispatchResult<SystemGlobalLightSnapshot>
handleGetSystemGlobalLightMessage(GetSystemGlobalLightMessage&& message, const MessageContext& context,
                                  RenderingManager* renderingManager)
{
    (void)message;
    (void)context;

    return buildSystemGlobalLightSnapshot(renderingManager);
}

[[nodiscard]] inline MessageDispatchResult<SystemGlobalLightSnapshot>
handlePostSystemGlobalBrightnessMessage(PostSystemGlobalBrightnessMessage&& message, const MessageContext& context,
                                        RenderingManager* renderingManager)
{
    if (renderingManager == nullptr)
    {
        return std::unexpected(std::vector{MessageDispatchError::unsupported(context.correlationId)});
    }

    if (!renderingManager->setGlobalBrightness(message.brightness))
    {
        return std::unexpected(std::vector{MessageDispatchError::failed(
            context.correlationId, std::string(MessageDispatchFailedCode), "Global brightness update was rejected")});
    }

    return buildSystemGlobalLightSnapshot(renderingManager);
}
static constexpr std::string_view SystemControlOwner = "SystemControl";
} // namespace Detail

[[nodiscard]] inline bool registerSystemControlMessages(MessageBus& messageBus,
                                                        RenderingManager* renderingManager = nullptr,
                                                        IRuntimeControlSurface* runtimeControl = nullptr)
{
    return messageBus.registerHandler(
               Detail::SystemControlOwner,
               HandlerRegistration<GetSystemGlobalLightMessage>{
                   .messageId = GetSystemGlobalLightMessage::MessageId,
                   .messageSchema = {},
                   .responseSchema = SystemGlobalLightSnapshotJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       GetSystemGlobalLightMessage::MessageId,
                       {Control::makeHttpGetTransportBinding("/system/global-light")}, true),
                   .invoke = [renderingManager](GetSystemGlobalLightMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<GetSystemGlobalLightMessage::Result>
                   { return Detail::handleGetSystemGlobalLightMessage(std::move(message), context, renderingManager); },
                   .deserializePayload = [](JsonObjectConst, const MessageContext&)
                       -> std::expected<GetSystemGlobalLightMessage, MessageDispatchError>
                   { return GetSystemGlobalLightMessage{}; },
                   .serializeResult = [](SystemGlobalLightSnapshot snapshot,
                                         const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
                   { return serializeSystemGlobalLightSnapshot(snapshot); },
               }) &&
           messageBus.registerHandler(
               Detail::SystemControlOwner,
               HandlerRegistration<GetSystemRuntimeStatusMessage>{
                   .messageId = GetSystemRuntimeStatusMessage::MessageId,
                   .messageSchema = {},
                   .responseSchema = SystemRuntimeStatusJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       GetSystemRuntimeStatusMessage::MessageId,
                       {Control::makeHttpGetTransportBinding("/system/runtime/status")}, true),
                   .invoke = [runtimeControl](GetSystemRuntimeStatusMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<GetSystemRuntimeStatusMessage::Result>
                   { return Detail::handleGetSystemRuntimeStatusMessage(std::move(message), context, runtimeControl); },
                   .deserializePayload = {},
                   .serializeResult = [](SystemRuntimeStatus status,
                                         const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
                   { return serializeSystemRuntimeStatus(status); },
               }) &&
           messageBus.registerHandler(
               Detail::SystemControlOwner,
               HandlerRegistration<PostSystemRuntimeShutdownMessage>{
                   .messageId = PostSystemRuntimeShutdownMessage::MessageId,
                   .messageSchema = {},
                   .responseSchema = SystemMutationResponseJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PostSystemRuntimeShutdownMessage::MessageId,
                       {Control::makeHttpPostTransportBinding("/system/runtime/shutdown")}, true),
                   .invoke = [runtimeControl](PostSystemRuntimeShutdownMessage&& message, const MessageContext& context)
                       -> MessageDispatchResult<PostSystemRuntimeShutdownMessage::Result>
                   {
                       return Detail::handlePostSystemRuntimeShutdownMessage(std::move(message), context,
                                                                             runtimeControl);
                   },
                   .deserializePayload = {},
                   .serializeResult = [](SystemMutationResponse response,
                                         const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
                   { return serializeSystemMutationResponse(response); },
               }) &&
           messageBus.registerHandler(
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
                   .invoke = [renderingManager](PostSystemGlobalLightStateMessage&& message,
                                                const MessageContext& context)
                       -> MessageDispatchResult<PostSystemGlobalLightStateMessage::Result>
                   {
                       return Detail::handlePostSystemGlobalLightStateMessage(std::move(message), context,
                                                                              renderingManager);
                   },
                   .deserializePayload = [](JsonObjectConst payload, const MessageContext&)
                       -> std::expected<PostSystemGlobalLightStateMessage, MessageDispatchError>
                   {
                       if (auto validation = Detail::validateSystemGlobalLightStatePayload(payload);
                           validation.has_value())
                       {
                           return std::unexpected(std::move(*validation));
                       }

                       return PostSystemGlobalLightStateMessage{.state = std::string(payload["state"] | "off")};
                   },
                   .serializeResult = [](SystemGlobalLightState state,
                                         const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
                   { return serializeSystemGlobalLightState(state); },
               }) &&
           messageBus.registerHandler(
               Detail::SystemControlOwner,
               HandlerRegistration<PostSystemGlobalBrightnessMessage>{
                   .messageId = PostSystemGlobalBrightnessMessage::MessageId,
                   .messageSchema = PostSystemGlobalBrightnessMessage::JsonSchema,
                   .responseSchema = SystemGlobalLightSnapshotJsonSchema,
                   .transportBindings = Control::makeRequestReplyTransportBindings(
                       PostSystemGlobalBrightnessMessage::MessageId,
                       {Control::makeHttpPostTransportBinding("/system/global-brightness")}, true),
                   .invoke = [renderingManager](PostSystemGlobalBrightnessMessage&& message,
                                                const MessageContext& context)
                       -> MessageDispatchResult<PostSystemGlobalBrightnessMessage::Result>
                   {
                       return Detail::handlePostSystemGlobalBrightnessMessage(std::move(message), context,
                                                                              renderingManager);
                   },
                   .deserializePayload = [](JsonObjectConst payload, const MessageContext&)
                       -> std::expected<PostSystemGlobalBrightnessMessage, MessageDispatchError>
                   {
                       if (auto validation = Detail::validateSystemGlobalBrightnessPayload(payload);
                           validation.has_value())
                       {
                           return std::unexpected(std::move(*validation));
                       }

                       return PostSystemGlobalBrightnessMessage{.brightness = static_cast<Color::ComponentType>(
                                                                    payload["brightness"] | static_cast<uint32_t>(0u))};
                   },
                   .serializeResult = [](SystemGlobalLightSnapshot snapshot,
                                         const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
                   { return serializeSystemGlobalLightSnapshot(snapshot); },
               });
}

} // namespace PicoLED::MsgBus::System

namespace PicoLED
{

[[nodiscard]] inline bool registerSystemControlMessages(MessageBus& messageBus)
{
    return MsgBus::System::registerSystemControlMessages(messageBus, nullptr, nullptr);
}

} // namespace PicoLED