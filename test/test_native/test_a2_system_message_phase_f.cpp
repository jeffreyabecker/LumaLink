#include "../support/include/ConsolidatedNativeSuite.h"

#include <string>

#include <unity.h>

#include "msgbus/MessageBus.h"
#include "msgbus/system/SystemControlMessageRegistration.h"

using PicoLED::registerSystemControlMessages;
using PicoLED::MsgBus::MessageBus;
using PicoLED::MsgBus::Control::ControlCatalogSnapshot;
using PicoLED::MsgBus::Control::GetControlCatalogMessage;
using PicoLED::MsgBus::System::parseSystemGlobalLightState;
using PicoLED::MsgBus::System::parseSystemMutationResponse;
using PicoLED::MsgBus::System::PostSystemGlobalLightStateMessage;
using PicoLED::MsgBus::System::PostSystemRebootMessage;
using PicoLED::MsgBus::System::SystemGlobalLightState;
using PicoLED::MsgBus::System::SystemGlobalLightStateJsonSchema;
using PicoLED::MsgBus::System::SystemMutationResponse;
using PicoLED::MsgBus::System::SystemMutationResponseJsonSchema;

namespace
{

const PicoLED::MsgBus::Control::TransportBindingDescriptor*
findBinding(const PicoLED::MsgBus::Control::ControlCatalogEntry& entry, const std::string_view transportId)
{
    for (const auto& binding : entry.transportBindings)
    {
        if (binding.transportId == transportId)
        {
            return &binding;
        }
    }

    return nullptr;
}

class SystemMessageFixture
{
  public:
    SystemMessageFixture() { TEST_ASSERT_TRUE(registerSystemControlMessages(messageBus)); }

    MessageBus messageBus;
};

ControlCatalogSnapshot dispatchControlCatalogSnapshotForTest(const MessageBus& bus)
{
    const auto result = bus.dispatch(GetControlCatalogMessage{}, "test");
    TEST_ASSERT_TRUE(result.has_value());
    return result.value();
}

void test_system_phase_f_messages_use_http_like_ids()
{
    TEST_ASSERT_EQUAL_STRING("system.reboot", std::string(PostSystemRebootMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("system.global-light-state.set",
                             std::string(PostSystemGlobalLightStateMessage::MessageId).c_str());
}

void test_system_phase_f_typed_dispatch_returns_mutation_response()
{
    SystemMessageFixture fixture;

    const auto result = fixture.messageBus.dispatch(PostSystemRebootMessage{}, "http", 41, 1234);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result->schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(0, result->stateVersion);
    TEST_ASSERT_TRUE(result->previousStateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(0, *result->previousStateVersion);
}

void test_system_phase_f_json_dispatch_routes_global_light_state_message()
{
    SystemMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = PostSystemGlobalLightStateMessage::MessageId.data();
    request["correlationId"] = 81;
    JsonObject payloadJson = request["payload"].to<JsonObject>();
    payloadJson["state"] = "off";

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_STRING(PostSystemGlobalLightStateMessage::MessageId.data(), response["messageId"] | "");
    TEST_ASSERT_EQUAL_UINT32(81, response["correlationId"] | 0);

    const SystemGlobalLightState payload = parseSystemGlobalLightState(response["payload"].as<JsonObjectConst>());
    TEST_ASSERT_EQUAL_STRING("off", payload.state.c_str());
}

void test_system_phase_f_json_dispatch_rejects_invalid_global_light_state()
{
    SystemMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = PostSystemGlobalLightStateMessage::MessageId.data();
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["state"] = "dim";

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial", 92, 0);
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_FALSE(response["ok"] | true);
    TEST_ASSERT_EQUAL_STRING("MSG_PAYLOAD_INVALID", response["code"] | "");
    TEST_ASSERT_EQUAL_UINT32(92, response["correlationId"] | 0);
}

void test_system_phase_f_registration_descriptors_include_ported_messages()
{
    SystemMessageFixture fixture;

    const ControlCatalogSnapshot catalog = dispatchControlCatalogSnapshotForTest(fixture.messageBus);

    TEST_ASSERT_EQUAL_UINT32(2, catalog.registrationVersion);
    TEST_ASSERT_EQUAL_UINT32(3, static_cast<uint32_t>(catalog.messages.size()));
    TEST_ASSERT_EQUAL_STRING("control.catalog.get", catalog.messages[0].messageId.c_str());
    const auto* catalogHttpBinding = findBinding(catalog.messages[0], "http");
    const auto* catalogWebsocketBinding = findBinding(catalog.messages[0], "websocket.rpc");
    TEST_ASSERT_NOT_NULL(catalogHttpBinding);
    TEST_ASSERT_NOT_NULL(catalogWebsocketBinding);
    TEST_ASSERT_EQUAL_STRING("rest.GET", catalogHttpBinding->bindingKind.c_str());
    TEST_ASSERT_EQUAL_STRING("/control/catalog", catalogHttpBinding->addressTemplate.c_str());
    TEST_ASSERT_EQUAL_STRING("system.global-light-state.set", catalog.messages[1].messageId.c_str());
    const auto* globalStateHttpBinding = findBinding(catalog.messages[1], "http");
    const auto* globalStateWebsocketBinding = findBinding(catalog.messages[1], "websocket.rpc");
    TEST_ASSERT_NOT_NULL(globalStateHttpBinding);
    TEST_ASSERT_NOT_NULL(globalStateWebsocketBinding);
    TEST_ASSERT_EQUAL_STRING("rest.POST", globalStateHttpBinding->bindingKind.c_str());
    TEST_ASSERT_EQUAL_STRING("/system/global-light-state", globalStateHttpBinding->addressTemplate.c_str());
    TEST_ASSERT_TRUE(catalog.messages[2].requestSchema.empty());
    TEST_ASSERT_EQUAL_STRING(SystemGlobalLightStateJsonSchema.data(), catalog.messages[1].responseSchema.c_str());
    TEST_ASSERT_EQUAL_STRING("system.reboot", catalog.messages[2].messageId.c_str());
    TEST_ASSERT_EQUAL_STRING(SystemMutationResponseJsonSchema.data(), catalog.messages[2].responseSchema.c_str());
    const auto* rebootHttpBinding = findBinding(catalog.messages[2], "http");
    const auto* rebootWebsocketBinding = findBinding(catalog.messages[2], "websocket.rpc");
    TEST_ASSERT_NOT_NULL(rebootHttpBinding);
    TEST_ASSERT_NOT_NULL(rebootWebsocketBinding);
    TEST_ASSERT_EQUAL_STRING("rest.POST", rebootHttpBinding->bindingKind.c_str());
    TEST_ASSERT_EQUAL_STRING("/system/reboot", rebootHttpBinding->addressTemplate.c_str());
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
    RUN_TEST(test_system_phase_f_messages_use_http_like_ids);
    RUN_TEST(test_system_phase_f_typed_dispatch_returns_mutation_response);

    RUN_TEST(test_system_phase_f_json_dispatch_routes_global_light_state_message);
    RUN_TEST(test_system_phase_f_json_dispatch_rejects_invalid_global_light_state);
    RUN_TEST(test_system_phase_f_registration_descriptors_include_ported_messages);
    return UNITY_END();
}

int run_test_a2_system_message_phase_f()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}