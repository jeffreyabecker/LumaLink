#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "msgbus/MessageBus.h"

namespace PicoLED
{

struct ControlCatalogEntry
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["messageId","requestSchema","responseSchema"],"properties":{"messageId":{"type":"string"},"requestSchema":{"type":"string"},"responseSchema":{"type":"string"}}})json";

    std::string messageId;
    std::string requestSchema;
    std::string responseSchema;
};

struct ControlCatalogSnapshot
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","registrationVersion","messages"],"properties":{"schemaVersion":{"type":"integer"},"registrationVersion":{"type":"integer"},"messages":{"type":"array","items":{"type":"object","required":["messageId","requestSchema","responseSchema"],"properties":{"messageId":{"type":"string"},"requestSchema":{"type":"string"},"responseSchema":{"type":"string"}}}}}})json";

    uint32_t schemaVersion = 1;
    uint32_t registrationVersion = 0;
    std::vector<ControlCatalogEntry> messages;
};

struct GetControlCatalogMessage
{
    static constexpr std::string_view MessageId = "get /control/catalog";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    using Result = ControlCatalogSnapshot;
};

inline JsonDocument toJsonDocument(const ControlCatalogEntry& entry)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["messageId"] = entry.messageId.c_str();
    json["requestSchema"] = entry.requestSchema.c_str();
    json["responseSchema"] = entry.responseSchema.c_str();
    return document;
}

inline JsonDocument toJsonDocument(const ControlCatalogSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["registrationVersion"] = snapshot.registrationVersion;

    JsonArray messagesJson = json["messages"].to<JsonArray>();
    for (const ControlCatalogEntry& entry : snapshot.messages)
    {
        messagesJson.add(toJsonDocument(entry).as<JsonObjectConst>());
    }

    return document;
}

inline GetControlCatalogMessage parseGetControlCatalogMessage(const JsonObjectConst& json)
{
    (void)json;
    return GetControlCatalogMessage{};
}

class ControlCatalogProvider
{
  public:
    void bind(const MessageBus& messageBus) { messageBus_ = &messageBus; }

        bool isBound() const { return messageBus_ != nullptr; }

    [[nodiscard]] MessageDispatchResult<GetControlCatalogMessage::Result> handle(GetControlCatalogMessage&& message,
                                                                                 const MessageContext& context) const
    {
        (void)message;

        if (!isBound())
        {
            return std::unexpected(std::vector{MessageDispatchError::failed(
                context.correlationId, "CONTROL_CATALOG_UNAVAILABLE", "Control catalog provider is not initialized")});
        }

        return snapshot();
    }

    [[nodiscard]] ControlCatalogSnapshot snapshot() const
    {
        ControlCatalogSnapshot snapshot;

        if (messageBus_ == nullptr)
        {
            return snapshot;
        }

        snapshot.registrationVersion = messageBus_->registrationVersion();

        for (const MessageRegistrationDescriptor& registration : messageBus_->registeredMessages())
        {
            ControlCatalogEntry entry;
            entry.messageId = registration.messageId;
            entry.requestSchema = registration.messageSchema;
            entry.responseSchema = registration.responseSchema;
            snapshot.messages.push_back(std::move(entry));
        }

        return snapshot;
    }

  private:
    const MessageBus* messageBus_ = nullptr;
};

} // namespace PicoLED