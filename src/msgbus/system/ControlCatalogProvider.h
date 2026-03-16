#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "msgbus/MessageBus.h"

namespace PicoLED
{

struct SystemControlCatalogEntry
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["messageId","requestSchema","responseSchema"],"properties":{"messageId":{"type":"string"},"requestSchema":{"type":"string"},"responseSchema":{"type":"string"}}})json";

    std::string messageId;
    std::string requestSchema;
    std::string responseSchema;
};

struct SystemControlCatalogSnapshot
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","registrationVersion","messages"],"properties":{"schemaVersion":{"type":"integer"},"registrationVersion":{"type":"integer"},"messages":{"type":"array","items":{"type":"object","required":["messageId","requestSchema","responseSchema"],"properties":{"messageId":{"type":"string"},"requestSchema":{"type":"string"},"responseSchema":{"type":"string"}}}}}})json";

    uint32_t schemaVersion = 1;
    uint32_t registrationVersion = 0;
    std::vector<SystemControlCatalogEntry> messages;
};

struct GetControlCatalogMessage
{
    static constexpr std::string_view MessageId = "get /control/catalog";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    using Result = SystemControlCatalogSnapshot;

    [[nodiscard]] static GetControlCatalogMessage fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetControlCatalogMessage{};
    }
};

class SystemControlCatalogProvider
{
  public:
    void bind(const MessageBus& messageBus) { messageBus_ = &messageBus; }

    [[nodiscard]] bool isBound() const { return messageBus_ != nullptr; }

    [[nodiscard]] SystemControlCatalogSnapshot snapshot() const
    {
        SystemControlCatalogSnapshot snapshot;

        if (messageBus_ == nullptr)
        {
            return snapshot;
        }

        snapshot.registrationVersion = messageBus_->registrationVersion();

        for (const MessageRegistrationDescriptor& registration : messageBus_->registeredMessages())
        {
            snapshot.messages.push_back(SystemControlCatalogEntry{
                .messageId = std::string(registration.messageId),
                .requestSchema = std::string(registration.messageSchema),
                .responseSchema = std::string(registration.responseSchema),
            });
        }

        return snapshot;
    }

  private:
    const MessageBus* messageBus_ = nullptr;
};

class GetControlCatalogMessageHandler
{
  public:
    void bind(const SystemControlCatalogProvider& provider) { provider_ = &provider; }

    [[nodiscard]] MessageDispatchResult<GetControlCatalogMessage::Result> handle(GetControlCatalogMessage&& message,
                                                                                 const MessageContext& context) const
    {
        (void)message;

        if (provider_ == nullptr || !provider_->isBound())
        {
            return std::unexpected(
                std::vector{MessageDispatchError::failed(context.correlationId, "CONTROL_CATALOG_UNAVAILABLE",
                                                         "System control catalog provider is not initialized")});
        }

        return provider_->snapshot();
    }

  private:
    const SystemControlCatalogProvider* provider_ = nullptr;
};

template <> struct JsonContractTraits<SystemControlCatalogEntry>
{
    [[nodiscard]] static SystemControlCatalogEntry fromJsonObject(const JsonObjectConst& json)
    {
        SystemControlCatalogEntry entry;
        entry.messageId = json["messageId"] | "";
        entry.requestSchema = json["requestSchema"] | "";
        entry.responseSchema = json["responseSchema"] | "";
        return entry;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const SystemControlCatalogEntry& entry)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["messageId"] = entry.messageId.c_str();
        json["requestSchema"] = entry.requestSchema.c_str();
        json["responseSchema"] = entry.responseSchema.c_str();
        return document;
    }
};

template <> struct JsonContractTraits<SystemControlCatalogSnapshot>
{
    [[nodiscard]] static SystemControlCatalogSnapshot fromJsonObject(const JsonObjectConst& json)
    {
        SystemControlCatalogSnapshot snapshot;
        snapshot.schemaVersion = json["schemaVersion"] | 1;
        snapshot.registrationVersion = json["registrationVersion"] | 0;

        for (JsonVariantConst messageValue : json["messages"].as<JsonArrayConst>())
        {
            snapshot.messages.push_back(
                PicoLED::fromJsonObject<SystemControlCatalogEntry>(messageValue.as<JsonObjectConst>()));
        }

        return snapshot;
    }

    [[nodiscard]] static JsonDocument toJsonDocument(const SystemControlCatalogSnapshot& snapshot)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["schemaVersion"] = snapshot.schemaVersion;
        json["registrationVersion"] = snapshot.registrationVersion;

        JsonArray messagesJson = json["messages"].to<JsonArray>();
        for (const SystemControlCatalogEntry& entry : snapshot.messages)
        {
            JsonObject messageJson = messagesJson.add<JsonObject>();
            messageJson["messageId"] = entry.messageId.c_str();
            messageJson["requestSchema"] = entry.requestSchema.c_str();
            messageJson["responseSchema"] = entry.responseSchema.c_str();
        }

        return document;
    }
};

} // namespace PicoLED