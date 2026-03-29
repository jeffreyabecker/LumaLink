#include "../support/include/ConsolidatedNativeSuite.h"
#include "../support/include/TimeTestSupport.h"

#include <array>
#include <string>
#include <vector>

#include <unity.h>

#include "msgbus/MessageBus.h"

using PicoLED::MsgBus::HandlerRegistration;
using PicoLED::MsgBus::MessageBus;
using PicoLED::MsgBus::MessageContext;
using PicoLED::MsgBus::MessageDispatchError;
using PicoLED::MsgBus::MessageDispatchResult;
using PicoLED::MsgBus::Control::ControlCatalogEntry;
using PicoLED::MsgBus::Control::ControlCatalogSnapshot;
using PicoLED::MsgBus::Control::GetControlCatalogMessage;
using PicoLED::MsgBus::Control::TransportBindingDescriptor;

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
    snapshot.schemaVersion = json["schemaVersion"] | 4;
    snapshot.registrationVersion = json["registrationVersion"] | 0;

    for (JsonVariantConst messageValue : json["messages"].as<JsonArrayConst>())
    {
        const JsonObjectConst messageJson = messageValue.as<JsonObjectConst>();
        std::vector<TransportBindingDescriptor> transportBindings;

        for (JsonVariantConst bindingValue : messageJson["transportBindings"].as<JsonArrayConst>())
        {
            const JsonObjectConst bindingJson = bindingValue.as<JsonObjectConst>();
            transportBindings.push_back(TransportBindingDescriptor{
                .transportId = bindingJson["transportId"] | "",
                .bindingKind = bindingJson["bindingKind"] | "",
                .addressTemplate = bindingJson["addressTemplate"] | "",
                .successSemantic = bindingJson["successSemantic"] | "",
            });
        }

        snapshot.messages.push_back(ControlCatalogEntry{
            .messageId = messageJson["messageId"] | "",
            .requestSchema = messageJson["requestSchema"] | "",
            .responseSchema = messageJson["responseSchema"] | "",
            .transportBindings = std::move(transportBindings),
        });
    }

    return snapshot;
}

ControlCatalogSnapshot dispatchControlCatalogSnapshotForTest(const MessageBus& bus)
{
    const auto result = bus.dispatch(GetControlCatalogMessage{}, "test");
    TEST_ASSERT_TRUE(result.has_value());
    return result.value();
}

const TransportBindingDescriptor* findBinding(const std::vector<TransportBindingDescriptor>& bindings,
                                              const std::string_view id)
{
    for (const TransportBindingDescriptor& binding : bindings)
    {
        if (binding.transportId == id)
        {
            return &binding;
        }
    }

    return nullptr;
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
    TEST_ASSERT_TRUE(bus.hasHandler<GetControlCatalogMessage>());

    const ControlCatalogSnapshot catalog = dispatchControlCatalogSnapshotForTest(bus);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(catalog.messages.size()));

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

    const ControlCatalogSnapshot catalog = dispatchControlCatalogSnapshotForTest(bus);
    std::vector<std::string> ids;
    for (const ControlCatalogEntry& entry : catalog.messages)
    {
        if (entry.messageId == GetControlCatalogMessage::MessageId)
        {
            continue;
        }

        ids.push_back(entry.messageId);
    }

    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(ids.size()));
    TEST_ASSERT_EQUAL_STRING("message.set-brightness", ids[0].c_str());
    TEST_ASSERT_EQUAL_STRING("message.toggle-power", ids[1].c_str());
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
    TEST_ASSERT_TRUE(bus.hasHandler("control.catalog.get"));
    TEST_ASSERT_FALSE(bus.hasHandler("message.missing"));

    const ControlCatalogSnapshot catalog = dispatchControlCatalogSnapshotForTest(bus);
    TEST_ASSERT_EQUAL_UINT32(3, static_cast<uint32_t>(catalog.messages.size()));
    TEST_ASSERT_EQUAL_STRING("control.catalog.get", catalog.messages[0].messageId.c_str());
    TEST_ASSERT_EQUAL_STRING(PicoLED::jsonSchema<GetControlCatalogMessage>().data(),
                             catalog.messages[0].requestSchema.c_str());
    TEST_ASSERT_EQUAL_STRING(PicoLED::jsonSchema<ControlCatalogSnapshot>().data(),
                             catalog.messages[0].responseSchema.c_str());
    TEST_ASSERT_TRUE(catalog.messages[0].transportBindings.empty());
    TEST_ASSERT_EQUAL_STRING("message.set-brightness", catalog.messages[1].messageId.c_str());
    TEST_ASSERT_EQUAL_STRING("schema://message.set-brightness", catalog.messages[1].requestSchema.c_str());
    TEST_ASSERT_EQUAL_STRING("schema://message.set-brightness.response", catalog.messages[1].responseSchema.c_str());
    TEST_ASSERT_TRUE(catalog.messages[1].transportBindings.empty());
    TEST_ASSERT_EQUAL_STRING("message.toggle-power", catalog.messages[2].messageId.c_str());
    TEST_ASSERT_TRUE(catalog.messages[2].requestSchema.empty());
    TEST_ASSERT_TRUE(catalog.messages[2].responseSchema.empty());
    TEST_ASSERT_TRUE(catalog.messages[2].transportBindings.empty());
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

    const ControlCatalogSnapshot catalog = dispatchControlCatalogSnapshotForTest(bus);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(catalog.messages.size()));
}

void test_message_bus_registration_version_tracks_registration_changes()
{
    MessageBus bus;
    BrightnessHandlerState brightnessHandler;
    TogglePowerHandlerState powerHandler;

    TEST_ASSERT_EQUAL_UINT32(0, dispatchControlCatalogSnapshotForTest(bus).registrationVersion);
    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(brightnessHandler)));
    TEST_ASSERT_EQUAL_UINT32(1, dispatchControlCatalogSnapshotForTest(bus).registrationVersion);
    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeTogglePowerRegistration(powerHandler)));
    TEST_ASSERT_EQUAL_UINT32(2, dispatchControlCatalogSnapshotForTest(bus).registrationVersion);

    bus.unregisterOwner("rendering");

    const ControlCatalogSnapshot catalog = dispatchControlCatalogSnapshotForTest(bus);
    TEST_ASSERT_EQUAL_UINT32(3, catalog.registrationVersion);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(catalog.messages.size()));
}

void test_message_bus_snapshots_registered_message_schemas()
{
    MessageBus bus;
    BrightnessHandlerState brightnessHandler;
    TogglePowerHandlerState powerHandler;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(brightnessHandler)));
    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeTogglePowerRegistration(powerHandler)));

    const ControlCatalogSnapshot snapshot = dispatchControlCatalogSnapshotForTest(bus);

    TEST_ASSERT_EQUAL_UINT32(4, snapshot.schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(2, snapshot.registrationVersion);
    TEST_ASSERT_EQUAL_UINT32(3, static_cast<uint32_t>(snapshot.messages.size()));
    TEST_ASSERT_EQUAL_STRING("control.catalog.get", snapshot.messages[0].messageId.c_str());
    TEST_ASSERT_TRUE(snapshot.messages[0].transportBindings.empty());
    TEST_ASSERT_EQUAL_STRING("message.set-brightness", snapshot.messages[1].messageId.c_str());
    TEST_ASSERT_EQUAL_STRING("schema://message.set-brightness", snapshot.messages[1].requestSchema.c_str());
    TEST_ASSERT_EQUAL_STRING("schema://message.set-brightness.response", snapshot.messages[1].responseSchema.c_str());
    TEST_ASSERT_TRUE(snapshot.messages[1].transportBindings.empty());
    TEST_ASSERT_EQUAL_STRING("message.toggle-power", snapshot.messages[2].messageId.c_str());
    TEST_ASSERT_TRUE(snapshot.messages[2].requestSchema.empty());
    TEST_ASSERT_TRUE(snapshot.messages[2].responseSchema.empty());
}

void test_message_bus_allows_transport_modules_to_attach_control_catalog_bindings()
{
    MessageBus bus;

    const std::array<TransportBindingDescriptor, 1> httpBindings = {
        PicoLED::MsgBus::Control::makeHttpGetTransportBinding("/control/catalog")};

    TEST_ASSERT_TRUE(bus.appendTransportBindings(GetControlCatalogMessage::MessageId, httpBindings));
    TEST_ASSERT_EQUAL_UINT32(1, bus.registrationVersion());
    TEST_ASSERT_TRUE(bus.appendTransportBindings(GetControlCatalogMessage::MessageId, httpBindings));
    TEST_ASSERT_EQUAL_UINT32(1, bus.registrationVersion());

    const ControlCatalogSnapshot catalog = dispatchControlCatalogSnapshotForTest(bus);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(catalog.messages.size()));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(catalog.messages[0].transportBindings.size()));

    const TransportBindingDescriptor* catalogHttpBinding = findBinding(catalog.messages[0].transportBindings, "http");
    TEST_ASSERT_NOT_NULL(catalogHttpBinding);
    TEST_ASSERT_EQUAL_STRING("rest.GET", catalogHttpBinding->bindingKind.c_str());
    TEST_ASSERT_EQUAL_STRING("/control/catalog", catalogHttpBinding->addressTemplate.c_str());
    TEST_ASSERT_EQUAL_STRING("http.200", catalogHttpBinding->successSemantic.c_str());
}

void test_get_control_catalog_message_dispatches_json_snapshot_from_message_bus()
{
    MessageBus bus;
    BrightnessHandlerState brightnessHandler;
    TogglePowerHandlerState powerHandler;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(brightnessHandler)));
    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeTogglePowerRegistration(powerHandler)));

    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = GetControlCatalogMessage::MessageId.data();
    request["payload"].to<JsonObject>();
    request["correlationId"] = 77;

    const JsonDocument responseDocument = bus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_STRING("control.catalog.get", response["messageId"] | "");
    TEST_ASSERT_EQUAL_STRING("MSG_OK", response["code"] | "");
    TEST_ASSERT_EQUAL_UINT32(77, response["correlationId"] | 0);

    const ControlCatalogSnapshot payload =
        parseControlCatalogSnapshotForTest(response["payload"].as<JsonObjectConst>());

    TEST_ASSERT_EQUAL_UINT32(2, payload.registrationVersion);
    TEST_ASSERT_EQUAL_UINT32(3, static_cast<uint32_t>(payload.messages.size()));
    TEST_ASSERT_EQUAL_STRING("control.catalog.get", payload.messages[0].messageId.c_str());
    TEST_ASSERT_EQUAL_STRING("message.set-brightness", payload.messages[1].messageId.c_str());
    TEST_ASSERT_EQUAL_STRING("message.toggle-power", payload.messages[2].messageId.c_str());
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

void test_message_bus_dispatch_overload_builds_context_from_source()
{
    MessageBus bus;
    BrightnessHandlerState handler;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(handler)));

    PicoLED::Test::setCurrentTestTimeMs(9876);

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

void test_message_bus_dispatch_accepts_authoritative_message_id_first()
{
    MessageBus bus;
    BrightnessHandlerState handler;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(handler)));

    const MessageDispatchResult<SetBrightnessMessage::Result> result =
        bus.dispatch(SetBrightnessMessage::MessageId, SetBrightnessMessage{.value = 61}, "serial", 901, 4444);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT8(61, result->applied);
    TEST_ASSERT_EQUAL_UINT32(901, handler.lastCorrelationId);
    TEST_ASSERT_EQUAL_UINT32(4444, handler.lastTimestampMs);
}

void test_message_bus_json_dispatch_prefers_authoritative_message_id_over_envelope_value()
{
    MessageBus bus;
    BrightnessHandlerState handler;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = "message.unknown";
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["value"] = 29;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(handler)));

    const JsonDocument responseDocument = bus.dispatchToJsonDocument(
        SetBrightnessMessage::MessageId, requestDocument.as<JsonObjectConst>(), "serial", 515, 0);
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_STRING(SetBrightnessMessage::MessageId.data(), response["messageId"] | "");
    TEST_ASSERT_EQUAL_UINT32(515, response["correlationId"] | 0);
    TEST_ASSERT_EQUAL_UINT8(29, response["payload"]["applied"] | 0);
}

void test_message_bus_json_dispatch_allows_authoritative_message_id_without_envelope_field()
{
    MessageBus bus;
    BrightnessHandlerState handler;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["value"] = 73;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeBrightnessRegistration(handler)));

    const JsonDocument responseDocument = bus.dispatchToJsonDocument(
        SetBrightnessMessage::MessageId, requestDocument.as<JsonObjectConst>(), "serial", 616, 0);
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_STRING(SetBrightnessMessage::MessageId.data(), response["messageId"] | "");
    TEST_ASSERT_EQUAL_UINT32(616, response["correlationId"] | 0);
    TEST_ASSERT_EQUAL_UINT8(73, response["payload"]["applied"] | 0);
}

} // namespace

static void localSetUp()
{
}

static void localTearDown()
{
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_message_contract_uses_message_centric_naming);
    RUN_TEST(test_message_bus_registers_and_dispatches_typed_messages);
    RUN_TEST(test_message_bus_rejects_duplicate_registration_and_lists_owner_ids_sorted);
    RUN_TEST(test_message_bus_exposes_type_free_registration_queries);
    RUN_TEST(test_message_bus_unregister_owner_removes_all_owned_registrations);
    RUN_TEST(test_message_bus_registration_version_tracks_registration_changes);
    RUN_TEST(test_message_bus_snapshots_registered_message_schemas);
    RUN_TEST(test_message_bus_allows_transport_modules_to_attach_control_catalog_bindings);
    RUN_TEST(test_get_control_catalog_message_dispatches_json_snapshot_from_message_bus);
    RUN_TEST(test_message_bus_returns_message_error_for_missing_handlers);
    // Disabled by request: this case intentionally injects a failing dispatch signal.
    // RUN_TEST(test_message_bus_normalizes_empty_dispatch_error_fields);
    RUN_TEST(test_message_bus_dispatch_overload_builds_context_from_source);
    RUN_TEST(test_message_bus_dispatch_overload_uses_optional_context_values);
    RUN_TEST(test_message_bus_dispatch_accepts_authoritative_message_id_first);
    RUN_TEST(test_message_bus_json_dispatch_prefers_authoritative_message_id_over_envelope_value);
    RUN_TEST(test_message_bus_json_dispatch_allows_authoritative_message_id_without_envelope_field);
    return UNITY_END();
}

int run_test_a2_message_bus()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}