#include <Arduino.h>

#include <unity.h>

#include "msgbus/JsonDocumentMessageDispatcher.h"
#include "msgbus/MessageEndpointRegistrar.h"

using PicoLED::IJsonDocumentDispatcher;
using PicoLED::IMessageHandler;
using PicoLED::JsonDocumentMessageDispatcher;
using PicoLED::JsonMessageBindingRegistry;
using PicoLED::JsonMessageRequestEnvelope;
using PicoLED::JsonMessageResponseEnvelope;
using PicoLED::MessageBus;
using PicoLED::MessageContext;
using PicoLED::MessageDispatchError;
using PicoLED::MessageDispatchResult;
using PicoLED::MessageEndpointRegistrar;
using PicoLED::MessageSource;
using PicoLED::parseJsonMessageRequestEnvelope;
using PicoLED::toJsonDocument;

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

class SetLevelHandler : public IMessageHandler<SetLevelMessage>
{
  public:
    MessageDispatchResult<Result> handle(const SetLevelMessage& message, const MessageContext& context) override
    {
        lastLevel = message.level;
        lastCorrelationId = context.correlationId;
        return Result{.applied = message.level};
    }

    uint8_t lastLevel = 0;
    uint32_t lastCorrelationId = 0;
};

std::expected<SetLevelMessage, MessageDispatchError> decodeSetLevelMessage(const JsonDocument& payloadDocument)
{
    const JsonVariantConst payload = payloadDocument.as<JsonVariantConst>();
    if (!payload.is<JsonObjectConst>())
    {
        return std::unexpected(MessageDispatchError::failed(0, "MSG_PAYLOAD_INVALID", "Payload must be an object"));
    }

    const JsonObjectConst json = payload.as<JsonObjectConst>();
    if (!json["level"].is<uint8_t>())
    {
        return std::unexpected(
            MessageDispatchError::failed(0, "MSG_PAYLOAD_INVALID", "Payload field 'level' must be an integer"));
    }

    return SetLevelMessage{.level = json["level"].as<uint8_t>()};
}

JsonDocument encodeSetLevelResult(const SetLevelMessage::Result& result)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["applied"] = result.applied;
    return document;
}

void test_json_message_request_envelope_uses_document_payload_not_payload_json()
{
    JsonMessageRequestEnvelope envelope;
    envelope.messageId = "message.set-level";
    envelope.hasPayload = true;
    JsonObject payload = envelope.payloadDocument.to<JsonObject>();
    payload["level"] = 12;

    const JsonDocument document = toJsonDocument(envelope);
    const JsonObjectConst json = document.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(json["payload"].is<JsonObjectConst>());
    TEST_ASSERT_TRUE(json["payloadJson"].isNull());
}

void test_json_message_response_envelope_uses_document_payload_not_payload_json()
{
    JsonMessageResponseEnvelope envelope;
    envelope.messageId = "message.set-level";
    envelope.ok = true;
    envelope.code = "MSG_OK";
    envelope.message = "Message handled";
    envelope.correlationId = 17;
    envelope.hasPayload = true;
    JsonObject payload = envelope.payloadDocument.to<JsonObject>();
    payload["applied"] = 17;

    const JsonDocument document = toJsonDocument(envelope);
    const JsonObjectConst json = document.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(json["payload"].is<JsonObjectConst>());
    TEST_ASSERT_TRUE(json["payloadJson"].isNull());
}

void test_json_message_binding_registry_rejects_duplicate_bindings()
{
    JsonMessageBindingRegistry registry;

    TEST_ASSERT_TRUE(registry.registerBinding<SetLevelMessage>(SetLevelMessage::MessageId, decodeSetLevelMessage,
                                                               encodeSetLevelResult));
    TEST_ASSERT_FALSE(registry.registerBinding<SetLevelMessage>(SetLevelMessage::MessageId, decodeSetLevelMessage,
                                                                encodeSetLevelResult));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(registry.bindingCount()));
    TEST_ASSERT_NOT_NULL(registry.find(SetLevelMessage::MessageId));
}

void test_message_endpoint_registrar_registers_handler_and_binding_together()
{
    MessageBus bus;
    JsonMessageBindingRegistry registry;
    MessageEndpointRegistrar registrar(bus, registry);
    SetLevelHandler handler;

    TEST_ASSERT_TRUE(
        registrar.registerEndpoint<SetLevelMessage>("rendering", handler, decodeSetLevelMessage, encodeSetLevelResult));
    TEST_ASSERT_TRUE(bus.hasHandler<SetLevelMessage>());
    TEST_ASSERT_NOT_NULL(registry.find(SetLevelMessage::MessageId));
}

void test_json_document_dispatcher_dispatches_request_and_returns_document_payload()
{
    MessageBus bus;
    JsonMessageBindingRegistry registry;
    MessageEndpointRegistrar registrar(bus, registry);
    SetLevelHandler handler;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = SetLevelMessage::MessageId;
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["level"] = 88;

    TEST_ASSERT_TRUE(
        registrar.registerEndpoint<SetLevelMessage>("rendering", handler, decodeSetLevelMessage, encodeSetLevelResult));

    const JsonDocumentMessageDispatcher dispatcher(bus, registry);
    const JsonDocument responseDocument = dispatcher.dispatch(requestDocument, MessageContext{
                                                                                   .source = MessageSource::Http,
                                                                                   .correlationId = 77,
                                                                                   .timestampMs = 0,
                                                                                   .actor = "http:test",
                                                                               });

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

void test_json_document_dispatcher_reports_invalid_request_shape()
{
    MessageBus bus;
    JsonMessageBindingRegistry registry;
    JsonDocument invalidRequest;
    invalidRequest.to<JsonArray>();

    const JsonDocumentMessageDispatcher dispatcher(bus, registry);
    const JsonDocument responseDocument = dispatcher.dispatch(invalidRequest, MessageContext{
                                                                                  .source = MessageSource::Module,
                                                                                  .correlationId = 91,
                                                                                  .timestampMs = 0,
                                                                                  .actor = "",
                                                                              });
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_FALSE(response["ok"] | true);
    TEST_ASSERT_EQUAL_STRING("MSG_REQUEST_INVALID", response["code"] | "");
    TEST_ASSERT_EQUAL_UINT32(91, response["correlationId"] | 0);
}

void test_json_document_dispatcher_reports_unsupported_message_id()
{
    MessageBus bus;
    JsonMessageBindingRegistry registry;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = "message.unknown";
    request["payload"].to<JsonObject>();

    const JsonDocumentMessageDispatcher dispatcher(bus, registry);
    const JsonDocument responseDocument = dispatcher.dispatch(requestDocument, MessageContext{
                                                                                   .source = MessageSource::Module,
                                                                                   .correlationId = 123,
                                                                                   .timestampMs = 0,
                                                                                   .actor = "",
                                                                               });
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_FALSE(response["ok"] | true);
    TEST_ASSERT_EQUAL_STRING("MSG_NOT_SUPPORTED", response["code"] | "");
    TEST_ASSERT_EQUAL_STRING("message.unknown", response["messageId"] | "");
    TEST_ASSERT_EQUAL_UINT32(123, response["correlationId"] | 0);
}

void test_json_document_dispatcher_is_usable_through_interface_only()
{
    MessageBus bus;
    JsonMessageBindingRegistry registry;
    MessageEndpointRegistrar registrar(bus, registry);
    SetLevelHandler handler;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = SetLevelMessage::MessageId;
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["level"] = 33;

    TEST_ASSERT_TRUE(
        registrar.registerEndpoint<SetLevelMessage>("rendering", handler, decodeSetLevelMessage, encodeSetLevelResult));

    const JsonDocumentMessageDispatcher dispatcher(bus, registry);
    const IJsonDocumentDispatcher& interfaceDispatcher = dispatcher;
    const JsonDocument responseDocument =
        interfaceDispatcher.dispatch(requestDocument, MessageContext{
                                                          .source = MessageSource::Module,
                                                          .correlationId = 205,
                                                          .timestampMs = 0,
                                                          .actor = "",
                                                      });

    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();
    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_UINT8(33, response["payload"]["applied"] | 0);
}

} // namespace

void setUp()
{
    setMillis(0);
}

void tearDown()
{
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_json_message_request_envelope_uses_document_payload_not_payload_json);
    RUN_TEST(test_json_message_response_envelope_uses_document_payload_not_payload_json);
    RUN_TEST(test_json_message_binding_registry_rejects_duplicate_bindings);
    RUN_TEST(test_message_endpoint_registrar_registers_handler_and_binding_together);
    RUN_TEST(test_json_document_dispatcher_dispatches_request_and_returns_document_payload);
    RUN_TEST(test_json_document_dispatcher_reports_invalid_request_shape);
    RUN_TEST(test_json_document_dispatcher_reports_unsupported_message_id);
    RUN_TEST(test_json_document_dispatcher_is_usable_through_interface_only);
    return UNITY_END();
}
