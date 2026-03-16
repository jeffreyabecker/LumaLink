#include <string>
#include <vector>

#include <Arduino.h>
#include <unity.h>

#include "msgbus/MessageBus.h"
#include "msgbus/control/ControlCatalogProvider.h"

using PicoLED::ControlCatalogEntry;
using PicoLED::ControlCatalogProvider;
using PicoLED::ControlCatalogSnapshot;
using PicoLED::GetControlCatalogMessage;
using PicoLED::HandlerRegistration;
using PicoLED::makeMessageContext;
using PicoLED::MessageBus;
using PicoLED::MessageContext;
using PicoLED::MessageDispatchError;
using PicoLED::MessageDispatchResult;
using PicoLED::MessageRegistrationDescriptor;
using PicoLED::parseGetControlCatalogMessage;

namespace
{

struct SetBrightnessMessage
{
    static constexpr std::string_view MessageId = "message.set-brightness";

    struct Result
    {
        uint8_t applied = 0;
    };

    uint8_t value = 0;
};

struct TogglePowerMessage
{
    static constexpr std::string_view MessageId = "message.toggle-power";

    struct Result
    {
        bool enabled = false;
    };

    bool enabled = false;
};

struct GetBrightnessMessage
{
    static constexpr std::string_view MessageId = "message.get-brightness";

    struct Result
    {
        uint8_t value = 0;
    };
};

} // namespace

namespace PicoLED
{

template <> struct JsonContractTraits<SetBrightnessMessage>
{
    static constexpr std::string_view JsonSchema = "schema://message.set-brightness";

    [[nodiscard]] static SetBrightnessMessage fromJsonObject(const JsonObjectConst json)
    {
        return SetBrightnessMessage{
            .value = static_cast<uint8_t>(json["value"] | 0),
        };
    }
};

template <> struct JsonContractTraits<SetBrightnessMessage::Result>
{
    static constexpr std::string_view JsonSchema = "schema://message.set-brightness.response";

    [[nodiscard]] static JsonDocument toJsonDocument(const SetBrightnessMessage::Result& result)
    {
        JsonDocument document;
        JsonObject json = document.to<JsonObject>();
        json["applied"] = result.applied;
        return document;
    }
};

} // namespace PicoLED

namespace
{

ControlCatalogSnapshot parseControlCatalogSnapshotForTest(const JsonObjectConst& json)
{
    ControlCatalogSnapshot snapshot;
    snapshot.schemaVersion = json["schemaVersion"] | 1;
    snapshot.registrationVersion = json["registrationVersion"] | 0;

    for (JsonVariantConst messageValue : json["messages"].as<JsonArrayConst>())
    {
        const JsonObjectConst messageJson = messageValue.as<JsonObjectConst>();

        snapshot.messages.push_back(ControlCatalogEntry{
            .messageId = messageJson["messageId"] | "",
            .requestSchema = messageJson["requestSchema"] | "",
            .responseSchema = messageJson["responseSchema"] | "",
        });
    }

    return snapshot;
}

struct BrightnessHandlerState
{
    uint8_t lastValue = 0;
    uint32_t lastCorrelationId = 0;
    uint32_t lastTimestampMs = 0;
    std::string_view lastSource{};
};

struct TogglePowerHandlerState
{
    bool lastEnabled = false;
};

HandlerRegistration<SetBrightnessMessage> makeBrightnessRegistration(BrightnessHandlerState& state)
{
    return HandlerRegistration<SetBrightnessMessage>{
        .messageId = SetBrightnessMessage::MessageId,
        .messageSchema = PicoLED::JsonContractTraits<SetBrightnessMessage>::JsonSchema,
        .responseSchema = PicoLED::JsonContractTraits<SetBrightnessMessage::Result>::JsonSchema,
        .invoke = [&state](SetBrightnessMessage&& message,
                           const MessageContext& context) -> MessageDispatchResult<SetBrightnessMessage::Result>
        {
            state.lastValue = message.value;
            state.lastCorrelationId = context.correlationId;
            state.lastTimestampMs = context.timestampMs;
            state.lastSource = context.source;

            return SetBrightnessMessage::Result{
                .applied = message.value,
            };
        },
        .deserializePayload = {},
        .serializeResult = {},
    };
}

HandlerRegistration<TogglePowerMessage> makeTogglePowerRegistration(TogglePowerHandlerState& state)
{
    return HandlerRegistration<TogglePowerMessage>{
        .messageId = TogglePowerMessage::MessageId,
        .messageSchema = {},
        .responseSchema = {},
        .invoke = [&state](TogglePowerMessage&& message,
                           const MessageContext&) -> MessageDispatchResult<TogglePowerMessage::Result>
        {
            state.lastEnabled = message.enabled;
            return TogglePowerMessage::Result{
                .enabled = message.enabled,
            };
        },
        .deserializePayload = {},
        .serializeResult = {},
    };
}

HandlerRegistration<SetBrightnessMessage> makeFailingBrightnessRegistration()
{
    return HandlerRegistration<SetBrightnessMessage>{
        .messageId = SetBrightnessMessage::MessageId,
        .messageSchema = PicoLED::JsonContractTraits<SetBrightnessMessage>::JsonSchema,
        .responseSchema = PicoLED::JsonContractTraits<SetBrightnessMessage::Result>::JsonSchema,
        .invoke = [](SetBrightnessMessage&&,
                     const MessageContext&) -> MessageDispatchResult<SetBrightnessMessage::Result>
        {
            return std::unexpected(std::vector{MessageDispatchError{
                .code = "",
                .message = "",
                .correlationId = 999,
            }});
        },
        .deserializePayload = {},
        .serializeResult = {},
    };
}

HandlerRegistration<GetControlCatalogMessage> makeControlCatalogRegistration(ControlCatalogProvider& provider)
{
    return HandlerRegistration<GetControlCatalogMessage>{
        .messageId = GetControlCatalogMessage::MessageId,
        .messageSchema = PicoLED::jsonSchema<GetControlCatalogMessage>(),
        .responseSchema = PicoLED::jsonSchema<ControlCatalogSnapshot>(),
        .invoke = [&provider](GetControlCatalogMessage&& message,
                              const MessageContext& context) -> MessageDispatchResult<ControlCatalogSnapshot>
        { return provider.handle(std::move(message), context); },
        .deserializePayload = [](JsonObjectConst payload,
                                 const MessageContext&) -> std::expected<GetControlCatalogMessage, MessageDispatchError>
        { return parseGetControlCatalogMessage(payload); },
        .serializeResult = [](ControlCatalogSnapshot snapshot,
                              const MessageContext&) -> std::expected<JsonDocument, MessageDispatchError>
        { return PicoLED::toJsonDocument(snapshot); },
    };
}

void test_message_contract_uses_message_centric_naming()
{
    static_assert(requires {
        { SetBrightnessMessage::MessageId } -> std::convertible_to<std::string_view>;
        typename SetBrightnessMessage::Result;
    });

    TEST_ASSERT_EQUAL_STRING("message.set-brightness", std::string(SetBrightnessMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("message.get-brightness", std::string(GetBrightnessMessage::MessageId).c_str());
}

void test_message_bus_registers_and_dispatches_typed_messages()
{
    MessageBus bus;
    BrightnessHandlerState handler;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(handler)));
    TEST_ASSERT_TRUE(bus.hasHandler<SetBrightnessMessage>());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(bus.handlerCount()));

    const MessageDispatchResult<SetBrightnessMessage::Result> result =
        bus.dispatch(SetBrightnessMessage{.value = 123}, "http", 42, 500);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT8(123, result->applied);
    TEST_ASSERT_EQUAL_UINT8(123, handler.lastValue);
    TEST_ASSERT_EQUAL_UINT32(42, handler.lastCorrelationId);
    TEST_ASSERT_EQUAL_UINT32(500, handler.lastTimestampMs);
    TEST_ASSERT_EQUAL_STRING("http", handler.lastSource.data());
}

void test_message_bus_rejects_duplicate_registration_and_lists_owner_ids_sorted()
{
    MessageBus bus;
    BrightnessHandlerState brightnessHandler;
    BrightnessHandlerState duplicateHandler;
    TogglePowerHandlerState powerHandler;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(brightnessHandler)));
    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeTogglePowerRegistration(powerHandler)));
    TEST_ASSERT_FALSE(bus.registerHandler("other", makeBrightnessRegistration(duplicateHandler)));

    std::vector<std::string_view> ids;
    for (const std::string_view id : bus.registeredMessagesForOwner("rendering"))
    {
        ids.push_back(id);
    }

    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(ids.size()));
    TEST_ASSERT_EQUAL_STRING("message.set-brightness", std::string(ids[0]).c_str());
    TEST_ASSERT_EQUAL_STRING("message.toggle-power", std::string(ids[1]).c_str());
}

void test_message_bus_exposes_type_free_registration_queries()
{
    MessageBus bus;
    BrightnessHandlerState brightnessHandler;
    TogglePowerHandlerState powerHandler;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(brightnessHandler)));
    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeTogglePowerRegistration(powerHandler)));

    TEST_ASSERT_TRUE(bus.hasHandler("message.set-brightness"));
    TEST_ASSERT_TRUE(bus.hasHandler("message.toggle-power"));
    TEST_ASSERT_FALSE(bus.hasHandler("message.missing"));

    const std::span<const MessageRegistrationDescriptor> descriptors = bus.registeredMessages();
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(descriptors.size()));
    TEST_ASSERT_EQUAL_STRING("message.set-brightness", std::string(descriptors[0].messageId).c_str());
    TEST_ASSERT_EQUAL_STRING("schema://message.set-brightness", std::string(descriptors[0].messageSchema).c_str());
    TEST_ASSERT_EQUAL_STRING("schema://message.set-brightness.response",
                             std::string(descriptors[0].responseSchema).c_str());
    TEST_ASSERT_EQUAL_STRING("message.toggle-power", std::string(descriptors[1].messageId).c_str());
    TEST_ASSERT_TRUE(descriptors[1].messageSchema.empty());
    TEST_ASSERT_TRUE(descriptors[1].responseSchema.empty());
}

void test_message_bus_unregister_owner_removes_all_owned_registrations()
{
    MessageBus bus;
    BrightnessHandlerState brightnessHandler;
    TogglePowerHandlerState powerHandler;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(brightnessHandler)));
    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeTogglePowerRegistration(powerHandler)));

    bus.unregisterOwner("rendering");

    TEST_ASSERT_FALSE(bus.hasHandler<SetBrightnessMessage>());
    TEST_ASSERT_FALSE(bus.hasHandler<TogglePowerMessage>());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(bus.handlerCount()));
}

void test_message_bus_registration_version_tracks_registration_changes()
{
    MessageBus bus;
    BrightnessHandlerState brightnessHandler;
    TogglePowerHandlerState powerHandler;

    TEST_ASSERT_EQUAL_UINT32(0, bus.registrationVersion());
    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(brightnessHandler)));
    TEST_ASSERT_EQUAL_UINT32(1, bus.registrationVersion());
    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeTogglePowerRegistration(powerHandler)));
    TEST_ASSERT_EQUAL_UINT32(2, bus.registrationVersion());

    bus.unregisterOwner("rendering");

    TEST_ASSERT_EQUAL_UINT32(3, bus.registrationVersion());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(bus.registeredMessages().size()));
}

void test_control_catalog_provider_snapshots_registered_message_schemas()
{
    MessageBus bus;
    BrightnessHandlerState brightnessHandler;
    TogglePowerHandlerState powerHandler;
    ControlCatalogProvider provider;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(brightnessHandler)));
    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeTogglePowerRegistration(powerHandler)));

    provider.bind(bus);

    const ControlCatalogSnapshot snapshot = provider.snapshot();

    TEST_ASSERT_EQUAL_UINT32(1, snapshot.schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(2, snapshot.registrationVersion);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(snapshot.messages.size()));
    TEST_ASSERT_EQUAL_STRING("message.set-brightness", snapshot.messages[0].messageId.c_str());
    TEST_ASSERT_EQUAL_STRING("schema://message.set-brightness", snapshot.messages[0].requestSchema.c_str());
    TEST_ASSERT_EQUAL_STRING("schema://message.set-brightness.response", snapshot.messages[0].responseSchema.c_str());
    TEST_ASSERT_EQUAL_STRING("message.toggle-power", snapshot.messages[1].messageId.c_str());
    TEST_ASSERT_TRUE(snapshot.messages[1].requestSchema.empty());
    TEST_ASSERT_TRUE(snapshot.messages[1].responseSchema.empty());
}

void test_get_control_catalog_message_dispatches_json_snapshot_from_provider()
{
    MessageBus sourceBus;
    MessageBus queryBus;
    BrightnessHandlerState brightnessHandler;
    TogglePowerHandlerState powerHandler;
    ControlCatalogProvider provider;

    TEST_ASSERT_TRUE(sourceBus.registerHandler("rendering", makeBrightnessRegistration(brightnessHandler)));
    TEST_ASSERT_TRUE(sourceBus.registerHandler("rendering", makeTogglePowerRegistration(powerHandler)));

    provider.bind(sourceBus);

    TEST_ASSERT_TRUE(queryBus.registerHandler("kernel", makeControlCatalogRegistration(provider)));

    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = GetControlCatalogMessage::MessageId.data();
    request["payload"].to<JsonObject>();
    request["correlationId"] = 77;

    const JsonDocument responseDocument =
        queryBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_STRING("get /control/catalog", response["messageId"] | "");
    TEST_ASSERT_EQUAL_STRING("MSG_OK", response["code"] | "");
    TEST_ASSERT_EQUAL_UINT32(77, response["correlationId"] | 0);

    const ControlCatalogSnapshot payload = parseControlCatalogSnapshotForTest(response["payload"].as<JsonObjectConst>());

    TEST_ASSERT_EQUAL_UINT32(2, payload.registrationVersion);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(payload.messages.size()));
    TEST_ASSERT_EQUAL_STRING("message.set-brightness", payload.messages[0].messageId.c_str());
    TEST_ASSERT_EQUAL_STRING("message.toggle-power", payload.messages[1].messageId.c_str());
}

void test_message_bus_returns_message_error_for_missing_handlers()
{
    MessageBus bus;

    const MessageDispatchResult<GetBrightnessMessage::Result> result =
        bus.dispatch(GetBrightnessMessage{}, "module", 77, 0);

    TEST_ASSERT_FALSE(result.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(result.error().size()));
    TEST_ASSERT_EQUAL_STRING("MSG_NOT_SUPPORTED", result.error()[0].code.c_str());
    TEST_ASSERT_EQUAL_STRING("No handler registered for message", result.error()[0].message.c_str());
    TEST_ASSERT_EQUAL_UINT32(77, result.error()[0].correlationId);
}

void test_message_bus_normalizes_empty_dispatch_error_fields()
{
    MessageBus bus;
    const auto registration = makeFailingBrightnessRegistration();

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", registration));

    const MessageDispatchResult<SetBrightnessMessage::Result> result =
        bus.dispatch(SetBrightnessMessage{.value = 88}, "module", 91, 0);

    TEST_ASSERT_FALSE(result.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(result.error().size()));
    TEST_ASSERT_EQUAL_STRING("MSG_DISPATCH_FAILED", result.error()[0].code.c_str());
    TEST_ASSERT_EQUAL_STRING("Message dispatch failed", result.error()[0].message.c_str());
    TEST_ASSERT_EQUAL_UINT32(91, result.error()[0].correlationId);
}

void test_make_message_context_builds_timestamp_and_correlation()
{
    setMillis(4321);

    const MessageContext firstContext = makeMessageContext("serial");
    const MessageContext secondContext = makeMessageContext("http");

    TEST_ASSERT_EQUAL_STRING("serial", firstContext.source.data());
    TEST_ASSERT_EQUAL_UINT32(4321, firstContext.timestampMs);
    TEST_ASSERT_NOT_EQUAL(0, firstContext.correlationId);
    TEST_ASSERT_EQUAL_STRING("http", secondContext.source.data());
    TEST_ASSERT_EQUAL_UINT32(4321, secondContext.timestampMs);
    TEST_ASSERT_TRUE(secondContext.correlationId > firstContext.correlationId);
}

void test_message_bus_dispatch_overload_builds_context_from_source()
{
    MessageBus bus;
    BrightnessHandlerState handler;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(handler)));

    setMillis(9876);

    const MessageDispatchResult<SetBrightnessMessage::Result> result =
        bus.dispatch(SetBrightnessMessage{.value = 44}, "serial");

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT8(44, result->applied);
    TEST_ASSERT_EQUAL_UINT32(9876, handler.lastTimestampMs);
    TEST_ASSERT_EQUAL_STRING("serial", handler.lastSource.data());
    TEST_ASSERT_NOT_EQUAL(0, handler.lastCorrelationId);
}

void test_message_bus_dispatch_overload_uses_optional_context_values()
{
    MessageBus bus;
    BrightnessHandlerState handler;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(handler)));

    const MessageDispatchResult<SetBrightnessMessage::Result> result =
        bus.dispatch(SetBrightnessMessage{.value = 51}, "serial", 333, 444);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT8(51, result->applied);
    TEST_ASSERT_EQUAL_UINT32(333, handler.lastCorrelationId);
    TEST_ASSERT_EQUAL_UINT32(444, handler.lastTimestampMs);
    TEST_ASSERT_EQUAL_STRING("serial", handler.lastSource.data());
}

} // namespace

void setUp()
{
}

void tearDown()
{
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_message_contract_uses_message_centric_naming);
    RUN_TEST(test_message_bus_registers_and_dispatches_typed_messages);
    RUN_TEST(test_message_bus_rejects_duplicate_registration_and_lists_owner_ids_sorted);
    RUN_TEST(test_message_bus_exposes_type_free_registration_queries);
    RUN_TEST(test_message_bus_unregister_owner_removes_all_owned_registrations);
    RUN_TEST(test_message_bus_registration_version_tracks_registration_changes);
    RUN_TEST(test_control_catalog_provider_snapshots_registered_message_schemas);
    RUN_TEST(test_get_control_catalog_message_dispatches_json_snapshot_from_provider);
    RUN_TEST(test_message_bus_returns_message_error_for_missing_handlers);
    RUN_TEST(test_message_bus_normalizes_empty_dispatch_error_fields);
    RUN_TEST(test_make_message_context_builds_timestamp_and_correlation);
    RUN_TEST(test_message_bus_dispatch_overload_builds_context_from_source);
    RUN_TEST(test_message_bus_dispatch_overload_uses_optional_context_values);
    return UNITY_END();
}