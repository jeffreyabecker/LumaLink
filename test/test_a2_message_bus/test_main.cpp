#include <string>
#include <vector>

#include <Arduino.h>
#include <unity.h>

#include "msgbus/MessageBus.h"

using PicoLED::HasMessageId;
using PicoLED::IMessageHandler;
using PicoLED::MessageBus;
using PicoLED::MessageContext;
using PicoLED::MessageDispatchError;
using PicoLED::MessageDispatchResult;
using PicoLED::MessageSource;
using PicoLED::NormalizedMessageResult;
using PicoLED::makeMessageContext;
using PicoLED::messageId;
using PicoLED::normalizeMessageSuccess;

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

class BrightnessHandler : public IMessageHandler<SetBrightnessMessage>
{
  public:
    MessageDispatchResult<Result> handle(const SetBrightnessMessage& message, const MessageContext& context) override
    {
        lastValue = message.value;
        lastCorrelationId = context.correlationId;
        lastTimestampMs = context.timestampMs;
        lastSource = context.source;
        lastActor = context.actor;

        return Result{
            .applied = message.value,
        };
    }

    uint8_t lastValue = 0;
    uint32_t lastCorrelationId = 0;
    uint32_t lastTimestampMs = 0;
    MessageSource lastSource = MessageSource::Module;
    std::string lastActor;
};

class DuplicateBrightnessHandler : public IMessageHandler<SetBrightnessMessage>
{
  public:
    MessageDispatchResult<Result> handle(const SetBrightnessMessage& message, const MessageContext&) override
    {
        return Result{
            .applied = message.value,
        };
    }
};

class TogglePowerHandler : public IMessageHandler<TogglePowerMessage>
{
  public:
    MessageDispatchResult<Result> handle(const TogglePowerMessage& message, const MessageContext&) override
    {
        return Result{
            .enabled = message.enabled,
        };
    }
};

class FailingBrightnessHandler : public IMessageHandler<SetBrightnessMessage>
{
  public:
    MessageDispatchResult<Result> handle(const SetBrightnessMessage&, const MessageContext&) override
    {
        return std::unexpected(MessageDispatchError{
            .code = "",
            .message = "",
            .correlationId = 999,
        });
    }
};

void test_message_id_helper_uses_message_centric_naming()
{
    static_assert(HasMessageId<SetBrightnessMessage>);

    TEST_ASSERT_EQUAL_STRING("message.set-brightness", std::string(messageId<SetBrightnessMessage>()).c_str());
    TEST_ASSERT_EQUAL_STRING("message.get-brightness", std::string(messageId<GetBrightnessMessage>()).c_str());
}

void test_message_bus_registers_and_dispatches_typed_messages()
{
    MessageBus bus;
    BrightnessHandler handler;

    TEST_ASSERT_TRUE(bus.registerHandler<SetBrightnessMessage>("rendering", handler));
    TEST_ASSERT_TRUE(bus.hasHandler<SetBrightnessMessage>());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(bus.handlerCount()));

    const MessageContext context{
        .source = MessageSource::Http,
        .correlationId = 42,
        .timestampMs = 500,
        .actor = "tester",
    };

    const MessageDispatchResult<SetBrightnessMessage::Result> result =
        bus.dispatch(SetBrightnessMessage{.value = 123}, context);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT8(123, result->applied);
    TEST_ASSERT_EQUAL_UINT8(123, handler.lastValue);
    TEST_ASSERT_EQUAL_UINT32(42, handler.lastCorrelationId);
    TEST_ASSERT_EQUAL_UINT32(500, handler.lastTimestampMs);
    TEST_ASSERT_EQUAL(static_cast<int>(MessageSource::Http), static_cast<int>(handler.lastSource));
    TEST_ASSERT_EQUAL_STRING("tester", handler.lastActor.c_str());
}

void test_message_bus_rejects_duplicate_registration_and_lists_owner_ids_sorted()
{
    MessageBus bus;
    BrightnessHandler brightnessHandler;
    DuplicateBrightnessHandler duplicateHandler;
    TogglePowerHandler powerHandler;

    TEST_ASSERT_TRUE(bus.registerHandler<SetBrightnessMessage>("rendering", brightnessHandler));
    TEST_ASSERT_TRUE(bus.registerHandler<TogglePowerMessage>("rendering", powerHandler));
    TEST_ASSERT_FALSE(bus.registerHandler<SetBrightnessMessage>("other", duplicateHandler));

    const std::vector<std::string> ids = bus.registeredMessageIdsForOwner("rendering");
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(ids.size()));
    TEST_ASSERT_EQUAL_STRING("message.set-brightness", ids[0].c_str());
    TEST_ASSERT_EQUAL_STRING("message.toggle-power", ids[1].c_str());
}

void test_message_bus_unregister_owner_removes_all_owned_registrations()
{
    MessageBus bus;
    BrightnessHandler brightnessHandler;
    TogglePowerHandler powerHandler;

    TEST_ASSERT_TRUE(bus.registerHandler<SetBrightnessMessage>("rendering", brightnessHandler));
    TEST_ASSERT_TRUE(bus.registerHandler<TogglePowerMessage>("rendering", powerHandler));

    bus.unregisterOwner("rendering");

    TEST_ASSERT_FALSE(bus.hasHandler<SetBrightnessMessage>());
    TEST_ASSERT_FALSE(bus.hasHandler<TogglePowerMessage>());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(bus.handlerCount()));
}

void test_message_bus_returns_message_error_for_missing_handlers()
{
    MessageBus bus;

    const MessageDispatchResult<GetBrightnessMessage::Result> result =
        bus.dispatch(GetBrightnessMessage{}, MessageContext{
                                                 .source = MessageSource::Module,
                                                 .correlationId = 77,
                                                 .timestampMs = 0,
                                                 .actor = "",
                                             });

    TEST_ASSERT_FALSE(result.has_value());
    TEST_ASSERT_EQUAL_STRING("MSG_NOT_SUPPORTED", result.error().code.c_str());
    TEST_ASSERT_EQUAL_STRING("No handler registered for message", result.error().message.c_str());
    TEST_ASSERT_EQUAL_UINT32(77, result.error().correlationId);
}

void test_message_bus_normalizes_empty_dispatch_error_fields()
{
    MessageBus bus;
    FailingBrightnessHandler handler;

    TEST_ASSERT_TRUE(bus.registerHandler<SetBrightnessMessage>("rendering", handler));

    const MessageDispatchResult<SetBrightnessMessage::Result> result =
        bus.dispatch(SetBrightnessMessage{.value = 88}, MessageContext{
                                                            .source = MessageSource::Module,
                                                            .correlationId = 91,
                                                            .timestampMs = 0,
                                                            .actor = "",
                                                        });

    TEST_ASSERT_FALSE(result.has_value());
    TEST_ASSERT_EQUAL_STRING("MSG_DISPATCH_FAILED", result.error().code.c_str());
    TEST_ASSERT_EQUAL_STRING("Message dispatch failed", result.error().message.c_str());
    TEST_ASSERT_EQUAL_UINT32(91, result.error().correlationId);
}

void test_make_message_context_builds_timestamp_and_correlation()
{
    setMillis(4321);

    const MessageContext firstContext = makeMessageContext(MessageSource::Serial, "serial:first");
    const MessageContext secondContext = makeMessageContext(MessageSource::Http, "http:second");

    TEST_ASSERT_EQUAL(static_cast<int>(MessageSource::Serial), static_cast<int>(firstContext.source));
    TEST_ASSERT_EQUAL_UINT32(4321, firstContext.timestampMs);
    TEST_ASSERT_EQUAL_STRING("serial:first", firstContext.actor.c_str());
    TEST_ASSERT_NOT_EQUAL(0, firstContext.correlationId);
    TEST_ASSERT_EQUAL(static_cast<int>(MessageSource::Http), static_cast<int>(secondContext.source));
    TEST_ASSERT_EQUAL_UINT32(4321, secondContext.timestampMs);
    TEST_ASSERT_TRUE(secondContext.correlationId > firstContext.correlationId);
}

void test_normalize_message_success_fills_default_metadata()
{
    const MessageContext context{
        .source = MessageSource::Module,
        .correlationId = 155,
        .timestampMs = 0,
        .actor = "",
    };

    const NormalizedMessageResult<SetBrightnessMessage::Result> normalized =
        normalizeMessageSuccess(SetBrightnessMessage::Result{.applied = 64}, context);

    TEST_ASSERT_TRUE(normalized.ok);
    TEST_ASSERT_EQUAL_STRING("MSG_OK", normalized.code.c_str());
    TEST_ASSERT_EQUAL_STRING("Message handled", normalized.message.c_str());
    TEST_ASSERT_EQUAL_UINT32(155, normalized.correlationId);
    TEST_ASSERT_EQUAL_UINT8(64, normalized.payload.applied);
}

void test_message_bus_dispatch_normalized_returns_metadata_and_payload()
{
    MessageBus bus;
    BrightnessHandler handler;

    TEST_ASSERT_TRUE(bus.registerHandler<SetBrightnessMessage>("rendering", handler));

    const MessageContext context{
        .source = MessageSource::Serial,
        .correlationId = 188,
        .timestampMs = 700,
        .actor = "serial:test",
    };

    const auto result = bus.dispatchNormalized(SetBrightnessMessage{.value = 77}, context);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_TRUE(result->ok);
    TEST_ASSERT_EQUAL_STRING("MSG_OK", result->code.c_str());
    TEST_ASSERT_EQUAL_STRING("Message handled", result->message.c_str());
    TEST_ASSERT_EQUAL_UINT32(188, result->correlationId);
    TEST_ASSERT_EQUAL_UINT8(77, result->payload.applied);
}

void test_message_bus_dispatch_overload_builds_context_from_source_and_actor()
{
    MessageBus bus;
    BrightnessHandler handler;

    TEST_ASSERT_TRUE(bus.registerHandler<SetBrightnessMessage>("rendering", handler));

    setMillis(9876);

    const MessageDispatchResult<SetBrightnessMessage::Result> result =
        bus.dispatch(SetBrightnessMessage{.value = 44}, MessageSource::Serial, "serial:shortcut");

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT8(44, result->applied);
    TEST_ASSERT_EQUAL_UINT32(9876, handler.lastTimestampMs);
    TEST_ASSERT_EQUAL(static_cast<int>(MessageSource::Serial), static_cast<int>(handler.lastSource));
    TEST_ASSERT_EQUAL_STRING("serial:shortcut", handler.lastActor.c_str());
    TEST_ASSERT_NOT_EQUAL(0, handler.lastCorrelationId);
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
    RUN_TEST(test_message_id_helper_uses_message_centric_naming);
    RUN_TEST(test_message_bus_registers_and_dispatches_typed_messages);
    RUN_TEST(test_message_bus_rejects_duplicate_registration_and_lists_owner_ids_sorted);
    RUN_TEST(test_message_bus_unregister_owner_removes_all_owned_registrations);
    RUN_TEST(test_message_bus_returns_message_error_for_missing_handlers);
    RUN_TEST(test_message_bus_normalizes_empty_dispatch_error_fields);
    RUN_TEST(test_make_message_context_builds_timestamp_and_correlation);
    RUN_TEST(test_normalize_message_success_fills_default_metadata);
    RUN_TEST(test_message_bus_dispatch_normalized_returns_metadata_and_payload);
    RUN_TEST(test_message_bus_dispatch_overload_builds_context_from_source_and_actor);
    return UNITY_END();
}