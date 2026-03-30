#include "../support/include/ConsolidatedNativeSuite.h"

#include <string>

#include <unity.h>

#include "msgbus/MessageBus.h"

using PicoLED::MsgBus::HandlerRegistration;
using PicoLED::MsgBus::MessageBus;
using PicoLED::MsgBus::MessageContext;
using PicoLED::MsgBus::MessageDispatchResult;

namespace
{

struct PingMessage
{
    static constexpr std::string_view MessageId = "test.ping";

    struct Result
    {
        bool ok = false;
    };
};

HandlerRegistration<PingMessage> makePingRegistration()
{
    auto transportBindings = PicoLED::MsgBus::Control::makeRequestReplyTransportBindings(
        PingMessage::MessageId, {PicoLED::MsgBus::Control::makeHttpPostTransportBinding("/test/ping")}, true);

    for (auto& binding : transportBindings)
    {
        if (binding.transportId == "http")
        {
            binding.successSemantic = "http.202";
        }
    }

    return HandlerRegistration<PingMessage>{
        .messageId = PingMessage::MessageId,
        .messageSchema = {},
        .responseSchema = {},
        .transportBindings = std::move(transportBindings),
        .invoke = [](PingMessage&&, const MessageContext&) -> MessageDispatchResult<PingMessage::Result>
        { return PingMessage::Result{.ok = true}; },
        .deserializePayload = {},
        .serializeResult = {},
    };
}

void test_message_registry_exposes_registered_message_descriptors()
{
    MessageBus bus;

    TEST_ASSERT_TRUE(bus.registerHandler("test-owner", makePingRegistration()));
    TEST_ASSERT_EQUAL_UINT32(1, bus.registrationVersion());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(bus.handlerCount()));

    const auto registrations = bus.registeredMessages();
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(registrations.size()));
    TEST_ASSERT_EQUAL_STRING("control.catalog.get", std::string(registrations[0].messageId).c_str());
    TEST_ASSERT_EQUAL_STRING(PingMessage::MessageId.data(), std::string(registrations[1].messageId).c_str());
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(registrations[1].transportBindings.size()));
    TEST_ASSERT_EQUAL_STRING("http", registrations[1].transportBindings[0].transportId.c_str());
    TEST_ASSERT_EQUAL_STRING("rest.POST", registrations[1].transportBindings[0].bindingKind.c_str());
    TEST_ASSERT_EQUAL_STRING("/test/ping", registrations[1].transportBindings[0].addressTemplate.c_str());
    TEST_ASSERT_EQUAL_STRING("http.202", registrations[1].transportBindings[0].successSemantic.c_str());
    TEST_ASSERT_EQUAL_STRING("websocket.rpc", registrations[1].transportBindings[1].transportId.c_str());
}

void test_message_registry_removes_owner_registrations_and_updates_version()
{
    MessageBus bus;

    TEST_ASSERT_TRUE(bus.registerHandler("test-owner", makePingRegistration()));
    bus.unregisterOwner("test-owner");

    TEST_ASSERT_EQUAL_UINT32(2, bus.registrationVersion());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(bus.handlerCount()));

    const auto registrations = bus.registeredMessages();
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(registrations.size()));
    TEST_ASSERT_EQUAL_STRING("control.catalog.get", std::string(registrations[0].messageId).c_str());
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
    RUN_TEST(test_message_registry_exposes_registered_message_descriptors);
    RUN_TEST(test_message_registry_removes_owner_registrations_and_updates_version);
    return UNITY_END();
}

int run_test_a2_message_registry()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}