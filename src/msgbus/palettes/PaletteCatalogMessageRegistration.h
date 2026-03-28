#pragma once

#include <string_view>
#include <utility>

#include "kernel/PaletteCatalogStore.h"
#include "msgbus/MessageBus.h"
#include "msgbus/palettes/PaletteCatalogMessages.h"

namespace PicoLED::MsgBus::Palettes
{

namespace Detail
{

static constexpr std::string_view PaletteCatalogOwner = "PaletteCatalog";

[[nodiscard]] inline PaletteCatalogSnapshot buildPaletteCatalogSnapshot(const PaletteCatalogStore& paletteStore)
{
    PaletteCatalogSnapshot snapshot;
    snapshot.stateVersion = static_cast<uint32_t>(paletteStore.catalogVersion());

    for (const PaletteCatalogEntry& palette : paletteStore.palettes())
    {
        snapshot.palettes.push_back(PaletteCatalogMessageEntry{
            .id = palette.id,
            .displayName = palette.displayName,
            .parameters = palette.parameters,
        });
    }

    return snapshot;
}

[[nodiscard]] inline MessageDispatchResult<PaletteCatalogSnapshot>
handleGetPaletteCatalogMessage(const PaletteCatalogStore& paletteStore, GetPaletteCatalogMessage&& message,
                               const MessageContext& context)
{
    (void)message;

    if (!paletteStore.ready())
    {
        return std::unexpected(std::vector{MessageDispatchError::failed(
            context.correlationId, "PALETTE_QUERY_UNAVAILABLE", "Palette catalog message handler is not initialized")});
    }

    return buildPaletteCatalogSnapshot(paletteStore);
}

} // namespace Detail

[[nodiscard]] inline bool registerPaletteCatalogMessages(MessageBus& messageBus,
                                                         const PaletteCatalogStore& paletteStore)
{
    return messageBus.registerHandler(
        Detail::PaletteCatalogOwner,
        HandlerRegistration<GetPaletteCatalogMessage>{
            .messageId = GetPaletteCatalogMessage::MessageId,
            .messageSchema = {},
            .responseSchema = PaletteCatalogSnapshot::JsonSchema,
            .transportBindings = Control::makeRequestReplyTransportBindings(
                GetPaletteCatalogMessage::MessageId, {Control::makeHttpGetTransportBinding("/palettes")}),
            .invoke = [&paletteStore](GetPaletteCatalogMessage&& message,
                                      const MessageContext& context) -> MessageDispatchResult<PaletteCatalogSnapshot>
            { return Detail::handleGetPaletteCatalogMessage(paletteStore, std::move(message), context); },
            .deserializePayload = [](JsonObjectConst, const MessageContext&)
                -> std::expected<GetPaletteCatalogMessage, MessageDispatchError> { return GetPaletteCatalogMessage{}; },
            .serializeResult = [](PaletteCatalogSnapshot snapshot,
                                  const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
            { return serializePaletteCatalogSnapshot(snapshot); },
        });
}

} // namespace PicoLED::MsgBus::Palettes

namespace PicoLED
{

[[nodiscard]] inline bool registerPaletteCatalogMessages(MessageBus& messageBus,
                                                         const PaletteCatalogStore& paletteStore)
{
    return MsgBus::Palettes::registerPaletteCatalogMessages(messageBus, paletteStore);
}

} // namespace PicoLED