#include <algorithm>
#include <memory>
#include <string>

#include <Arduino.h>
#include <unity.h>

#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectManager.h"
#include "kernel/RenderingManager.h"
#include "msgbus/MessageBus.h"
#include "msgbus/rendering/RenderingMessageRegistration.h"
#include "msgbus/rendering/RenderingMessages.h"
#include "render/RenderCommandQueue.h"

using PicoLED::ConfigurationManager;
using PicoLED::EffectManager;
using PicoLED::InMemoryRenderCommandQueue;
using PicoLED::OutputConfig;
using PicoLED::OutputKind;
using PicoLED::RenderingManager;
using PicoLED::SegmentDefinitionConfig;
using PicoLED::SegmentRunConfig;
using PicoLED::StripOutputConfig;
using PicoLED::MsgBus::Control::ControlCatalogEntry;
using PicoLED::MsgBus::Control::ControlCatalogSnapshot;
using PicoLED::MsgBus::Control::GetControlCatalogMessage;
using PicoLED::MsgBus::MessageBus;
using PicoLED::MsgBus::Rendering::DeleteRenderingOutputMessage;
using PicoLED::MsgBus::Rendering::GetRenderingOutputMessage;
using PicoLED::MsgBus::Rendering::GetRenderingSegmentStateMessage;
using PicoLED::MsgBus::Rendering::parseRenderingMutationResponse;
using PicoLED::MsgBus::Rendering::parseRenderingOutputSnapshot;
using PicoLED::MsgBus::Rendering::parseRenderingSegmentStateSnapshot;
using PicoLED::MsgBus::Rendering::PostRenderingOutputsMessage;
using PicoLED::MsgBus::Rendering::PutRenderingSegmentStateDisplayMessage;
using PicoLED::MsgBus::Rendering::PutRenderingSegmentStateEffectStageMessage;
using PicoLED::MsgBus::Rendering::registerRenderingMessages;
using PicoLED::MsgBus::Rendering::RenderingMutationResponse;
using PicoLED::MsgBus::Rendering::RenderingOutputSnapshot;
using PicoLED::MsgBus::Rendering::RenderingSegmentStateSnapshot;
using PicoLED::Render::BaseEffectPtr;
using PicoLED::Render::EffectRegistration;
using PicoLED::Test::HostFsFixture;

namespace
{

[[nodiscard]] std::string_view outputConfigKey(const OutputConfig& outputConfig)
{
    return std::visit([](const auto& concreteConfig) -> std::string_view { return concreteConfig.key; },
                      outputConfig.value);
}

[[nodiscard]] OutputConfig makeOutputConfig()
{
    StripOutputConfig strip;
    strip.key = "main";
    strip.length = 24;
    strip.pin = 2;
    return OutputConfig{OutputKind::Strip, strip};
}

[[nodiscard]] SegmentDefinitionConfig makeSegmentDefinition()
{
    SegmentDefinitionConfig segment;
    segment.title = "Front";
    segment.key = "front";
    segment.runs.push_back(SegmentRunConfig{
        .outputKey = "main",
        .physicalStart = 0,
        .physicalLength = 12,
    });
    return segment;
}

[[nodiscard]] EffectRegistration makeEffectRegistration()
{
    EffectRegistration registration;
    registration.id = "effects.test.wave";
    registration.displayName = "Test Wave";
    registration.sourceModule = "effects.test";
    registration.description = "Rendering msgbus test effect";
    registration.tags = "test";
    registration.factory = []() -> BaseEffectPtr { return {}; };
    return registration;
}

[[nodiscard]] ControlCatalogSnapshot dispatchControlCatalogSnapshotForTest(const MessageBus& bus)
{
    const auto result = bus.dispatch(GetControlCatalogMessage{}, "test");
    TEST_ASSERT_TRUE(result.has_value());
    return result.value();
}

[[nodiscard]] const ControlCatalogEntry*
findDescriptor(const ControlCatalogSnapshot& snapshot, const std::string_view messageId)
{
    const auto iterator = std::find_if(snapshot.messages.begin(), snapshot.messages.end(),
                                       [messageId](const ControlCatalogEntry& descriptor)
                                       { return descriptor.messageId == messageId; });
    if (iterator == snapshot.messages.end())
    {
        return nullptr;
    }

    return &(*iterator);
}

class RenderingMessageFixture
{
  public:
    RenderingMessageFixture()
        : configurationManager(filesystemFixture.filesystem(), "/config"), effectManager(configurationManager),
          renderingManager(configurationManager)
    {
        TEST_ASSERT_TRUE(configurationManager.begin());
        TEST_ASSERT_TRUE(effectManager.begin());

        renderingManager.bindEffectManager(effectManager);
        renderingManager.bindRenderCommandQueue(renderCommandQueue);

        TEST_ASSERT_TRUE(renderingManager.begin());
        TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration()));
        TEST_ASSERT_TRUE(renderingManager.addOutput(makeOutputConfig()));
        TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(makeSegmentDefinition()));
        TEST_ASSERT_TRUE(registerRenderingMessages(messageBus, renderingManager));

        renderCommandQueue.clear();
    }

    HostFsFixture filesystemFixture{};
    ConfigurationManager configurationManager;
    EffectManager effectManager;
    RenderingManager renderingManager;
    InMemoryRenderCommandQueue renderCommandQueue{};
    MessageBus messageBus;
};

void test_rendering_phase_f_messages_use_http_like_ids()
{
    TEST_ASSERT_EQUAL_STRING("post /rendering/outputs", std::string(PostRenderingOutputsMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("delete /rendering/output", std::string(DeleteRenderingOutputMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("put /rendering/segment-state/effect-stage",
                             std::string(PutRenderingSegmentStateEffectStageMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("put /rendering/segment-state/display",
                             std::string(PutRenderingSegmentStateDisplayMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("get /rendering/output", std::string(GetRenderingOutputMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("get /rendering/segment-state",
                             std::string(GetRenderingSegmentStateMessage::MessageId).c_str());
}

void test_rendering_phase_f_typed_dispatch_returns_output_snapshot()
{
    RenderingMessageFixture fixture;

    const auto result = fixture.messageBus.dispatch(GetRenderingOutputMessage{.outputKey = "main"}, "http", 301, 44);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result->schemaVersion);
    TEST_ASSERT_TRUE(result->stateVersion > 0);
    TEST_ASSERT_EQUAL_STRING("main", std::string(outputConfigKey(result->output)).c_str());
}

void test_rendering_phase_f_json_dispatch_updates_segment_effect_stage()
{
    RenderingMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = PutRenderingSegmentStateEffectStageMessage::MessageId.data();
    request["correlationId"] = 302;
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["segmentKey"] = "front";
    payload["stageIndex"] = 0;
    JsonObject effectStage = payload["effectStage"].to<JsonObject>();
    effectStage["eid"] = "effects.test.wave";
    effectStage["en"] = true;
    effectStage["prm"].to<JsonArray>();

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_STRING(PutRenderingSegmentStateEffectStageMessage::MessageId.data(), response["messageId"] | "");
    TEST_ASSERT_EQUAL_UINT32(302, response["correlationId"] | 0);

    const RenderingMutationResponse mutation =
        parseRenderingMutationResponse(response["payload"].as<JsonObjectConst>());
    TEST_ASSERT_TRUE(mutation.previousStateVersion.has_value());
    TEST_ASSERT_TRUE(mutation.stateVersion > *mutation.previousStateVersion);

    const auto segmentState =
        fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "front"}, "http", 303, 45);
    TEST_ASSERT_TRUE(segmentState.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(segmentState->segment.effectStages.size()));
    TEST_ASSERT_EQUAL_STRING("effects.test.wave", segmentState->segment.effectStages[0].effectId.c_str());
    TEST_ASSERT_TRUE(segmentState->segment.effectStages[0].enabled);
}

void test_rendering_phase_f_json_dispatch_routes_display_message_and_enqueues_render_work()
{
    RenderingMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = PutRenderingSegmentStateDisplayMessage::MessageId.data();
    request["correlationId"] = 304;
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["segmentKey"] = "front";
    payload["colors"] = "rgb8:/wAA";

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_UINT32(1, fixture.renderCommandQueue.count());

    const RenderingMutationResponse mutation =
        parseRenderingMutationResponse(response["payload"].as<JsonObjectConst>());
    TEST_ASSERT_TRUE(mutation.previousStateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(*mutation.previousStateVersion, mutation.stateVersion);
}

void test_rendering_phase_f_json_dispatch_reports_missing_output()
{
    RenderingMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = GetRenderingOutputMessage::MessageId.data();
    request["correlationId"] = 305;
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["outputKey"] = "missing";

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_FALSE(response["ok"] | true);
    TEST_ASSERT_EQUAL_STRING("RENDERING_OUTPUT_NOT_FOUND", response["code"] | "");
    TEST_ASSERT_EQUAL_UINT32(305, response["correlationId"] | 0);
}

void test_rendering_phase_f_registration_descriptors_include_all_rendering_messages()
{
    RenderingMessageFixture fixture;

    const ControlCatalogSnapshot catalog = dispatchControlCatalogSnapshotForTest(fixture.messageBus);

    TEST_ASSERT_EQUAL_UINT32(15, catalog.registrationVersion);
    TEST_ASSERT_EQUAL_UINT32(16, static_cast<uint32_t>(catalog.messages.size()));

    static constexpr std::string_view ExpectedMessageIds[] = {
        "post /rendering/outputs",
        "delete /rendering/output",
        "post /rendering/segments",
        "delete /rendering/segment-definition",
        "put /rendering/segment-state",
        "delete /rendering/segment-state",
        "put /rendering/segment-state/render-mode",
        "put /rendering/segment-state/palette",
        "put /rendering/segment-state/effect-stage",
        "delete /rendering/segment-state/effect-stage",
        "put /rendering/segment-state/effect-stages",
        "put /rendering/segment-state/display",
        "get /rendering/output",
        "get /rendering/segment-definition",
        "get /rendering/segment-state",
    };

    for (const std::string_view messageId : ExpectedMessageIds)
    {
        const ControlCatalogEntry* descriptor = findDescriptor(catalog, messageId);
        TEST_ASSERT_NOT_NULL(descriptor);
    }

    const ControlCatalogEntry* effectStageDescriptor =
        findDescriptor(catalog, PutRenderingSegmentStateEffectStageMessage::MessageId);
    TEST_ASSERT_NOT_NULL(effectStageDescriptor);
    TEST_ASSERT_EQUAL_STRING(PutRenderingSegmentStateEffectStageMessage::JsonSchema.data(),
                             effectStageDescriptor->requestSchema.c_str());

    const ControlCatalogEntry* segmentStateDescriptor =
        findDescriptor(catalog, GetRenderingSegmentStateMessage::MessageId);
    TEST_ASSERT_NOT_NULL(segmentStateDescriptor);
    TEST_ASSERT_EQUAL_STRING(RenderingSegmentStateSnapshot::JsonSchema.data(),
                             segmentStateDescriptor->responseSchema.c_str());
}

void test_rendering_phase_f_json_query_returns_output_snapshot_payload()
{
    RenderingMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = GetRenderingOutputMessage::MessageId.data();
    request["correlationId"] = 306;
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["outputKey"] = "main";

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_UINT32(306, response["correlationId"] | 0);

    const RenderingOutputSnapshot snapshot = parseRenderingOutputSnapshot(response["payload"].as<JsonObjectConst>());
    TEST_ASSERT_EQUAL_STRING("main", std::string(outputConfigKey(snapshot.output)).c_str());
    TEST_ASSERT_TRUE(snapshot.stateVersion > 0);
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
    RUN_TEST(test_rendering_phase_f_messages_use_http_like_ids);
    RUN_TEST(test_rendering_phase_f_typed_dispatch_returns_output_snapshot);
    RUN_TEST(test_rendering_phase_f_json_dispatch_updates_segment_effect_stage);
    RUN_TEST(test_rendering_phase_f_json_dispatch_routes_display_message_and_enqueues_render_work);
    RUN_TEST(test_rendering_phase_f_json_dispatch_reports_missing_output);
    RUN_TEST(test_rendering_phase_f_registration_descriptors_include_all_rendering_messages);
    RUN_TEST(test_rendering_phase_f_json_query_returns_output_snapshot_payload);
    return UNITY_END();
}