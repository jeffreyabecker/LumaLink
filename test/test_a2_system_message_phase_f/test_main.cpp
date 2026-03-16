#include <Arduino.h>

#include <string>

#include <unity.h>

#include "msgbus/MessageBus.h"
#include "msgbus/system/SystemControlMessageRegistration.h"

using PicoLED::MessageBus;
using PicoLED::MessageRegistrationDescriptor;
using PicoLED::parseSystemGlobalLightState;
using PicoLED::parseSystemMutationResponse;
using PicoLED::PostSystemGlobalLightStateMessage;
using PicoLED::PostSystemRebootMessage;
using PicoLED::registerSystemControlMessages;
using PicoLED::SystemGlobalLightState;
using PicoLED::SystemGlobalLightStateJsonSchema;
using PicoLED::SystemMutationResponse;
using PicoLED::SystemMutationResponseJsonSchema;

namespace
{

class SystemMessageFixture
{
  public:
    SystemMessageFixture() { TEST_ASSERT_TRUE(registerSystemControlMessages(messageBus, "kernel")); }

    MessageBus messageBus;
};

void test_system_phase_f_messages_use_http_like_ids()
{
    TEST_ASSERT_EQUAL_STRING("post /system/reboot", std::string(PostSystemRebootMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("post /system/global-light-state",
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
    TEST_ASSERT_EQUAL_STRING("CTL_PAYLOAD_INVALID", response["code"] | "");
    TEST_ASSERT_EQUAL_UINT32(92, response["correlationId"] | 0);
}

void test_system_phase_f_registration_descriptors_include_ported_messages()
{
    SystemMessageFixture fixture;

    const std::span<const MessageRegistrationDescriptor> descriptors = fixture.messageBus.registeredMessages();

    TEST_ASSERT_EQUAL_UINT32(2, fixture.messageBus.registrationVersion());
    TEST_ASSERT_EQUAL_UINT32(3, static_cast<uint32_t>(descriptors.size()));
    TEST_ASSERT_EQUAL_STRING("get /control/catalog", std::string(descriptors[0].messageId).c_str());
    TEST_ASSERT_EQUAL_STRING("post /system/global-light-state", std::string(descriptors[1].messageId).c_str());
    TEST_ASSERT_TRUE(std::string(descriptors[2].messageSchema).empty());
    TEST_ASSERT_EQUAL_STRING(SystemGlobalLightStateJsonSchema.data(),
                             std::string(descriptors[1].responseSchema).c_str());
    TEST_ASSERT_EQUAL_STRING("post /system/reboot", std::string(descriptors[2].messageId).c_str());
    TEST_ASSERT_EQUAL_STRING(SystemMutationResponseJsonSchema.data(),
                             std::string(descriptors[2].responseSchema).c_str());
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
    RUN_TEST(test_system_phase_f_messages_use_http_like_ids);
    RUN_TEST(test_system_phase_f_typed_dispatch_returns_mutation_response);

    RUN_TEST(test_system_phase_f_json_dispatch_routes_global_light_state_message);
    RUN_TEST(test_system_phase_f_json_dispatch_rejects_invalid_global_light_state);
    RUN_TEST(test_system_phase_f_registration_descriptors_include_ported_messages);
    return UNITY_END();
}