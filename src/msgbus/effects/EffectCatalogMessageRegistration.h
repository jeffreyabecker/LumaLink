#pragma once

#include <string_view>
#include <utility>

#include "kernel/EffectManager.h"
#include "msgbus/MessageBus.h"
#include "msgbus/effects/EffectCatalogMessages.h"

namespace PicoLED::MsgBus::Effects
{

namespace Detail
{

static constexpr std::string_view EffectCatalogOwner = "EffectCatalog";

[[nodiscard]] inline uint32_t effectCatalogStateVersion(const EffectManager& effectManager)
{
    return static_cast<uint32_t>(effectManager.registrations().size());
}

[[nodiscard]] inline EffectCatalogSnapshot buildEffectCatalogSnapshot(const EffectManager& effectManager)
{
    EffectCatalogSnapshot snapshot;
    snapshot.stateVersion = effectCatalogStateVersion(effectManager);
    snapshot.catalogVersion = effectCatalogStateVersion(effectManager);

    for (const Render::EffectRegistration& registration : effectManager.registrations())
    {
        snapshot.effects.push_back(EffectCatalogEntry{
            .id = registration.id,
            .displayName = registration.displayName,
            .sourceModule = registration.sourceModule,
            .description = registration.description,
            .tags = registration.tags,
            .parameters = registration.parameters,
        });
    }

    return snapshot;
}

[[nodiscard]] inline MessageDispatchResult<EffectCatalogSnapshot>
handleGetEffectCatalogMessage(const EffectManager& effectManager, GetEffectCatalogMessage&& message,
                              const MessageContext& context)
{
    (void)message;

    (void)context;

    return buildEffectCatalogSnapshot(effectManager);
}

} // namespace Detail

[[nodiscard]] inline bool registerEffectCatalogMessages(MessageBus& messageBus, const EffectManager& effectManager)
{
    return messageBus.registerHandler(
        Detail::EffectCatalogOwner,
        HandlerRegistration<GetEffectCatalogMessage>{
            .messageId = GetEffectCatalogMessage::MessageId,
            .messageSchema = {},
            .responseSchema = EffectCatalogSnapshot::JsonSchema,
            .transportBindings = Control::makeRequestReplyTransportBindings(
                GetEffectCatalogMessage::MessageId, {Control::makeHttpGetTransportBinding("/effects")}),
            .invoke = [&effectManager](GetEffectCatalogMessage&& message,
                                       const MessageContext& context) -> MessageDispatchResult<EffectCatalogSnapshot>
            { return Detail::handleGetEffectCatalogMessage(effectManager, std::move(message), context); },
            .deserializePayload = [](JsonObjectConst, const MessageContext&)
                -> std::expected<GetEffectCatalogMessage, MessageDispatchError> { return GetEffectCatalogMessage{}; },
            .serializeResult = [](EffectCatalogSnapshot snapshot,
                                  const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
            { return serializeEffectCatalogSnapshot(snapshot); },
        });
}

} // namespace PicoLED::MsgBus::Effects

namespace PicoLED
{

[[nodiscard]] inline bool registerEffectCatalogMessages(MessageBus& messageBus, const EffectManager& effectManager)
{
    return MsgBus::Effects::registerEffectCatalogMessages(messageBus, effectManager);
}

} // namespace PicoLED