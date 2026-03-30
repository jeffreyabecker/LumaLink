#include "../support/include/ConsolidatedNativeSuite.h"
#include "../support/include/TimeTestSupport.h"

#include <unity.h>

#include "msgbus/MessageBus.h"

using PicoLED::MsgBus::HandlerRegistration;
using PicoLED::MsgBus::MessageBus;
using PicoLED::MsgBus::MessageContext;
using PicoLED::MsgBus::MessageDispatchError;
using PicoLED::MsgBus::MessageDispatchResult;

namespace
{

struct SetLevelMessage
{
    static constexpr std::string_view MessageId = "message.set-level";

    struct Result
    {
        uint8_t applied = 0;
    };

    uint8_t level = 0;
};

struct RefreshMessage
{
    static constexpr std::string_view MessageId = "message.refresh";

    struct Result
    {
    };
};

} // namespace

namespace PicoLED
{

template <> struct JsonContractTraits<SetLevelMessage>
{
    static constexpr std::string_view JsonSchema = "schema://message.set-level";

    [[nodiscard]] static SetLevelMessage fromJsonObject(const JsonObjectConst json)
    {
        return SetLevelMessage{
            .level = static_cast<uint8_t>(json["level"] | 0),
        };
    }

    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst json)
    {
        if (!json["level"].is<uint8_t>())
        {
            return JsonValidationResult::failure("MSG_PAYLOAD_INVALID", "Payload field 'level' must be an integer");
        }

        return JsonValidationResult::success();
    }
};

template <> struct JsonContractTraits<SetLevelMessage::Result>
{
    static constexpr std::string_view JsonSchema = "schema://message.set-level.response";

    [[nodiscard]] static JsonDocument toJsonDocument(const SetLevelMessage::Result& result)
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

struct SetLevelHandlerState
{
    uint8_t lastLevel = 0;
    uint32_t lastCorrelationId = 0;
};

HandlerRegistration<SetLevelMessage> makeSetLevelRegistration(SetLevelHandlerState& state)
{
    return HandlerRegistration<SetLevelMessage>{
        .messageId = SetLevelMessage::MessageId,
        .messageSchema = PicoLED::JsonContractTraits<SetLevelMessage>::JsonSchema,
        .responseSchema = PicoLED::JsonContractTraits<SetLevelMessage::Result>::JsonSchema,
        .invoke = [&state](SetLevelMessage&& message,
                           const MessageContext& context) -> MessageDispatchResult<SetLevelMessage::Result>
        {
            state.lastLevel = message.level;
            state.lastCorrelationId = context.correlationId;
            return SetLevelMessage::Result{.applied = message.level};
        },
        .deserializePayload = {},
        .serializeResult = {},
    };
}

HandlerRegistration<RefreshMessage> makeRefreshRegistration(uint32_t& callCount)
{
    return HandlerRegistration<RefreshMessage>{
        .messageId = RefreshMessage::MessageId,
        .messageSchema = {},
        .responseSchema = {},
        .invoke = [&callCount](RefreshMessage&&, const MessageContext&) -> MessageDispatchResult<RefreshMessage::Result>
        {
            ++callCount;
            return RefreshMessage::Result{};
        },
        .deserializePayload = {},
        .serializeResult = {},
    };
}

void test_message_bus_register_handler_rejects_duplicate_message_ids()
{
    MessageBus bus;
    SetLevelHandlerState firstHandler;
    SetLevelHandlerState secondHandler;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeSetLevelRegistration(firstHandler)));
    TEST_ASSERT_FALSE(bus.registerHandler("rendering-2", makeSetLevelRegistration(secondHandler)));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(bus.handlerCount()));
}

void test_message_bus_register_handler_registers_typed_handler_and_document_dispatch()
{
    MessageBus bus;
    SetLevelHandlerState handler;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeSetLevelRegistration(handler)));
    TEST_ASSERT_TRUE(bus.hasHandler<SetLevelMessage>());
}

void test_message_bus_dispatch_to_json_document_routes_request_and_returns_document_payload()
{
    MessageBus bus;
    SetLevelHandlerState handler;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = SetLevelMessage::MessageId;
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["level"] = 88;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeSetLevelRegistration(handler)));

    const JsonDocument responseDocument =
        bus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "http", 77, 0);

    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();
    TEST_ASSERT_EQUAL_STRING(SetLevelMessage::MessageId.data(), response["messageId"] | "");
    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_STRING("MSG_OK", response["code"] | "");
    TEST_ASSERT_EQUAL_STRING("Message handled", response["message"] | "");
    TEST_ASSERT_EQUAL_UINT32(77, response["correlationId"] | 0);
    TEST_ASSERT_TRUE(response["payload"].is<JsonObjectConst>());
    TEST_ASSERT_EQUAL_UINT8(88, response["payload"]["applied"] | 0);
    TEST_ASSERT_TRUE(response["payloadJson"].isNull());
    TEST_ASSERT_EQUAL_UINT8(88, handler.lastLevel);
    TEST_ASSERT_EQUAL_UINT32(77, handler.lastCorrelationId);
}

void test_message_bus_dispatch_to_json_document_reports_invalid_request_shape()
{
    MessageBus bus;
    JsonDocument invalidRequest;
    invalidRequest.to<JsonArray>();

    const JsonDocument responseDocument =
        bus.dispatchToJsonDocument(invalidRequest.as<JsonObjectConst>(), "module", 91, 0);
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_FALSE(response["ok"] | true);
    TEST_ASSERT_EQUAL_STRING("MSG_REQUEST_INVALID", response["code"] | "");
    TEST_ASSERT_EQUAL_UINT32(91, response["correlationId"] | 0);
}

void test_message_bus_dispatch_to_json_document_reports_unsupported_message_id()
{
    MessageBus bus;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = "message.unknown";
    request["payload"].to<JsonObject>();

    const JsonDocument responseDocument =
        bus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "module", 123, 0);
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_FALSE(response["ok"] | true);
    TEST_ASSERT_EQUAL_STRING("MSG_NOT_SUPPORTED", response["code"] | "");
    TEST_ASSERT_EQUAL_STRING("message.unknown", response["messageId"] | "");
    TEST_ASSERT_EQUAL_UINT32(123, response["correlationId"] | 0);
}

void test_message_bus_dispatch_to_json_document_omits_payload_when_not_provided()
{
    MessageBus bus;
    SetLevelHandlerState handler;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = SetLevelMessage::MessageId;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeSetLevelRegistration(handler)));

    const JsonDocument responseDocument =
        bus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "module", 205, 0);

    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();
    TEST_ASSERT_FALSE(response["ok"] | true);
    TEST_ASSERT_EQUAL_STRING("MSG_REQUEST_INVALID", response["code"] | "");
    TEST_ASSERT_TRUE(response["payload"].isNull());
}

void test_message_bus_dispatch_to_json_document_allows_missing_payload_and_omits_response_payload_when_schema_is_empty()
{
    MessageBus bus;
    uint32_t callCount = 0;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = RefreshMessage::MessageId;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeRefreshRegistration(callCount)));

    const JsonDocument responseDocument =
        bus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "module", 305, 0);

    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();
    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_UINT32(1, callCount);
    TEST_ASSERT_TRUE(response["payload"].isNull());
}

void test_message_bus_dispatch_to_json_document_prefers_envelope_context_values()
{
    MessageBus bus;
    SetLevelHandlerState handler;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = SetLevelMessage::MessageId;
    request["correlationId"] = 901;
    request["timestampMs"] = 43210;
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["level"] = 33;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeSetLevelRegistration(handler)));

    const JsonDocument responseDocument =
        bus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "http", 77, 12);

    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();
    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_UINT32(901, response["correlationId"] | 0);
    TEST_ASSERT_EQUAL_UINT32(901, handler.lastCorrelationId);
}

void test_message_bus_dispatch_to_json_document_accepts_authoritative_message_id_first()
{
    MessageBus bus;
    SetLevelHandlerState handler;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["level"] = 64;

    TEST_ASSERT_TRUE(bus.registerHandler("rendering", makeSetLevelRegistration(handler)));

    const JsonDocument responseDocument =
        bus.dispatchToJsonDocument(SetLevelMessage::MessageId, requestDocument.as<JsonObjectConst>(), "http", 808, 0);

    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();
    TEST_ASSERT_EQUAL_STRING(SetLevelMessage::MessageId.data(), response["messageId"] | "");
    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_UINT32(808, response["correlationId"] | 0);
    TEST_ASSERT_EQUAL_UINT8(64, response["payload"]["applied"] | 0);
}

} // namespace

static void localSetUp()
{
    PicoLED::Test::setCurrentTestTimeMs(0);
}

static void localTearDown()
{
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_message_bus_register_handler_rejects_duplicate_message_ids);
    RUN_TEST(test_message_bus_register_handler_registers_typed_handler_and_document_dispatch);
    RUN_TEST(test_message_bus_dispatch_to_json_document_routes_request_and_returns_document_payload);
    RUN_TEST(test_message_bus_dispatch_to_json_document_reports_invalid_request_shape);
    RUN_TEST(test_message_bus_dispatch_to_json_document_reports_unsupported_message_id);
    RUN_TEST(test_message_bus_dispatch_to_json_document_omits_payload_when_not_provided);
    RUN_TEST(
        test_message_bus_dispatch_to_json_document_allows_missing_payload_and_omits_response_payload_when_schema_is_empty);
    RUN_TEST(test_message_bus_dispatch_to_json_document_prefers_envelope_context_values);
    RUN_TEST(test_message_bus_dispatch_to_json_document_accepts_authoritative_message_id_first);
    return UNITY_END();
}

int run_test_a2_json_message_dispatcher()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}