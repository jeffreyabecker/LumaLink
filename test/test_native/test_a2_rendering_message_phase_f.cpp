#include "../support/include/ConsolidatedNativeSuite.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>

#include <unity.h>

#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectManager.h"
#include "kernel/RenderingManager.h"
#include "module/ServiceRegistry.h"
#include "msgbus/MessageBus.h"
#include "msgbus/rendering/RenderingMessageRegistration.h"
#include "msgbus/rendering/RenderingMessages.h"
#include "modules/platform_native/firmware/NativeModule.h"
#include "render/OutputFactory.h"
#include "render/OutputJson.h"
#include "platform/native/InMemoryRenderCommandQueue.h"
#include "test/support/include/OutputTestBuilders.h"

using PicoLED::ConfigurationManager;
using PicoLED::EffectManager;
using PicoLED::InMemoryRenderCommandQueue;
using PicoLED::NativeModule;
using PicoLED::OutputFactory;
using PicoLED::RenderingManager;
using PicoLED::SegmentDefinitionConfig;
using PicoLED::SegmentRunConfig;
using PicoLED::ServiceRegistry;
using PicoLED::MsgBus::MessageBus;
using PicoLED::MsgBus::Control::ControlCatalogEntry;
using PicoLED::MsgBus::Control::ControlCatalogSnapshot;
using PicoLED::MsgBus::Control::GetControlCatalogMessage;
using PicoLED::MsgBus::Rendering::DeleteRenderingOutputMessage;
using PicoLED::MsgBus::Rendering::GetRenderingOutputCapabilitiesMessage;
using PicoLED::MsgBus::Rendering::GetRenderingOutputMessage;
using PicoLED::MsgBus::Rendering::GetRenderingOutputsMessage;
using PicoLED::MsgBus::Rendering::GetRenderingSegmentStateMessage;
using PicoLED::MsgBus::Rendering::parseRenderingMutationResponse;
using PicoLED::MsgBus::Rendering::parseRenderingOutputCapabilitiesSnapshot;
using PicoLED::MsgBus::Rendering::parseRenderingOutputSnapshot;
using PicoLED::MsgBus::Rendering::parseRenderingOutputsSnapshot;
using PicoLED::MsgBus::Rendering::parseRenderingSegmentStateSnapshot;
using PicoLED::MsgBus::Rendering::PostRenderingApplyMessage;
using PicoLED::MsgBus::Rendering::PostRenderingDiscardMessage;
using PicoLED::MsgBus::Rendering::PostRenderingOutputsMessage;
using PicoLED::MsgBus::Rendering::PutRenderingSegmentStateDisplayMessage;
using PicoLED::MsgBus::Rendering::PutRenderingSegmentStateEnabledMessage;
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

[[nodiscard]] PicoLED::OutputDefinition makeOutputConfig()
{
    return PicoLED::Test::makeStripOutputDefinition({
        .key = "main",
        .type = "print",
        .length = 24,
        .pin = 2,
    });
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

[[nodiscard]] const ControlCatalogEntry* findDescriptor(const ControlCatalogSnapshot& snapshot,
                                                        const std::string_view messageId)
{
    const auto iterator =
        std::find_if(snapshot.messages.begin(), snapshot.messages.end(),
                     [messageId](const ControlCatalogEntry& descriptor) { return descriptor.messageId == messageId; });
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
        : configurationManager(filesystemFixture.filesystem(), filesystemFixture.configRoot().c_str()),
          renderingManager(configurationManager)
    {
        TEST_ASSERT_TRUE(configurationManager.begin());

        renderingManager.bindEffectManager(effectManager);
        renderingManager.bindOutputFactory(outputFactory);
        renderingManager.bindRenderCommandQueue(renderCommandQueue);
        services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
        TEST_ASSERT_TRUE(nativeModule.initialize(services));

        TEST_ASSERT_TRUE(renderingManager.begin());
        TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration()));
        TEST_ASSERT_TRUE(renderingManager.addOutput(makeOutputConfig()));
        TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(makeSegmentDefinition()));
        TEST_ASSERT_TRUE(registerRenderingMessages(messageBus, renderingManager, outputFactory));

        renderCommandQueue.clear();
    }

    HostFsFixture filesystemFixture{};
    ConfigurationManager configurationManager;
    EffectManager effectManager;
    RenderingManager renderingManager;
    InMemoryRenderCommandQueue renderCommandQueue{};
    MessageBus messageBus;
    OutputFactory outputFactory;
    ServiceRegistry services;
    NativeModule nativeModule;
};

void test_rendering_phase_f_messages_use_http_like_ids()
{
    TEST_ASSERT_EQUAL_STRING("rendering.output.add", std::string(PostRenderingOutputsMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("rendering.output.remove", std::string(DeleteRenderingOutputMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("rendering.segment-state.effect-stage.set",
                             std::string(PutRenderingSegmentStateEffectStageMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("rendering.segment-state.enabled.set",
                             std::string(PutRenderingSegmentStateEnabledMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("rendering.segment-state.display.set",
                             std::string(PutRenderingSegmentStateDisplayMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("rendering.apply", std::string(PostRenderingApplyMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("rendering.discard", std::string(PostRenderingDiscardMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("rendering.outputs.get", std::string(GetRenderingOutputsMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("rendering.output-capabilities.get",
                             std::string(GetRenderingOutputCapabilitiesMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("rendering.output.get", std::string(GetRenderingOutputMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("rendering.segment-state.get",
                             std::string(GetRenderingSegmentStateMessage::MessageId).c_str());
}

void test_rendering_phase_f_typed_dispatch_returns_output_list_snapshot()
{
    RenderingMessageFixture fixture;

    const auto result = fixture.messageBus.dispatch(GetRenderingOutputsMessage{}, "http", 311, 50);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result->schemaVersion);
    TEST_ASSERT_TRUE(result->stateVersion > 0);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(result->outputs.size()));
    TEST_ASSERT_EQUAL_STRING("main", std::string(PicoLED::outputKey(result->outputs[0])).c_str());
}

void test_rendering_phase_f_typed_dispatch_returns_output_capabilities_snapshot()
{
    RenderingMessageFixture fixture;

    const auto result = fixture.messageBus.dispatch(GetRenderingOutputCapabilitiesMessage{}, "http", 312, 51);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result->schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(1, result->capabilityVersion);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(result->capabilities.size()));
    TEST_ASSERT_EQUAL_STRING("print", result->capabilities[0].type.c_str());
}

void test_rendering_phase_f_typed_dispatch_returns_output_snapshot()
{
    RenderingMessageFixture fixture;

    const auto result = fixture.messageBus.dispatch(GetRenderingOutputMessage{.outputKey = "main"}, "http", 301, 44);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result->schemaVersion);
    TEST_ASSERT_TRUE(result->stateVersion > 0);
    TEST_ASSERT_EQUAL_STRING("main", std::string(PicoLED::outputKey(result->output)).c_str());
}

void test_rendering_phase_f_json_dispatch_stages_segment_effect_stage_until_apply()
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
    TEST_ASSERT_EQUAL_UINT32(0, fixture.renderCommandQueue.count());

    const auto segmentState =
        fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "front"}, "http", 303, 45);
    TEST_ASSERT_TRUE(segmentState.has_value());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(segmentState->segment.effectStages.size()));

    const auto applyResult = fixture.messageBus.dispatch(PostRenderingApplyMessage{}, "http", 304, 46);
    TEST_ASSERT_TRUE(applyResult.has_value());
    TEST_ASSERT_TRUE(applyResult->previousStateVersion.has_value());
    TEST_ASSERT_TRUE(applyResult->stateVersion > *applyResult->previousStateVersion);
    TEST_ASSERT_EQUAL_UINT32(1, fixture.renderCommandQueue.count());

    const auto appliedSegmentState =
        fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "front"}, "http", 305, 47);
    TEST_ASSERT_TRUE(appliedSegmentState.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(appliedSegmentState->segment.effectStages.size()));
    TEST_ASSERT_EQUAL_STRING("effects.test.wave", appliedSegmentState->segment.effectStages[0].effectId.c_str());
    TEST_ASSERT_TRUE(appliedSegmentState->segment.effectStages[0].enabled);
}

void test_rendering_phase_f_json_dispatch_discard_drops_staged_segment_effect_change()
{
    RenderingMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = PutRenderingSegmentStateEffectStageMessage::MessageId.data();
    request["correlationId"] = 306;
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
    TEST_ASSERT_EQUAL_UINT32(0, fixture.renderCommandQueue.count());

    const auto discardResult = fixture.messageBus.dispatch(PostRenderingDiscardMessage{}, "http", 307, 48);
    TEST_ASSERT_TRUE(discardResult.has_value());
    TEST_ASSERT_TRUE(discardResult->previousStateVersion.has_value());
    TEST_ASSERT_TRUE(*discardResult->previousStateVersion > discardResult->stateVersion);

    const auto segmentState =
        fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "front"}, "http", 308, 49);
    TEST_ASSERT_TRUE(segmentState.has_value());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(segmentState->segment.effectStages.size()));
    TEST_ASSERT_EQUAL_UINT32(0, fixture.renderCommandQueue.count());
}

void test_rendering_phase_f_json_dispatch_stages_segment_enabled_change_until_apply()
{
    RenderingMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = PutRenderingSegmentStateEnabledMessage::MessageId.data();
    request["correlationId"] = 309;
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["segmentKey"] = "front";
    payload["enabled"] = false;

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_UINT32(0, fixture.renderCommandQueue.count());

    const auto stagedQuery = fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "front"},
                                                         "http", 310, 52);
    TEST_ASSERT_TRUE(stagedQuery.has_value());
    TEST_ASSERT_TRUE(stagedQuery->segment.enabled);

    const auto applyResult = fixture.messageBus.dispatch(PostRenderingApplyMessage{}, "http", 311, 53);
    TEST_ASSERT_TRUE(applyResult.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, fixture.renderCommandQueue.count());

    const auto appliedQuery = fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "front"},
                                                          "http", 312, 54);
    TEST_ASSERT_TRUE(appliedQuery.has_value());
    TEST_ASSERT_FALSE(appliedQuery->segment.enabled);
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

    TEST_ASSERT_EQUAL_UINT32(20, catalog.registrationVersion);
    TEST_ASSERT_EQUAL_UINT32(21, static_cast<uint32_t>(catalog.messages.size()));

    static constexpr std::string_view ExpectedMessageIds[] = {
        "rendering.output.add",
        "rendering.output.remove",
        "rendering.outputs.get",
        "rendering.output-capabilities.get",
        "rendering.segment-definition.add",
        "rendering.segment-definition.remove",
        "rendering.segment-state.upsert",
        "rendering.segment-state.remove",
        "rendering.segment-state.render-mode.set",
        "rendering.segment-state.enabled.set",
        "rendering.segment-state.palette.set",
        "rendering.segment-state.effect-stage.set",
        "rendering.segment-state.effect-stage.remove",
        "rendering.segment-state.effect-stages.set",
        "rendering.segment-state.display.set",
        "rendering.apply",
        "rendering.discard",
        "rendering.output.get",
        "rendering.segment-definition.get",
        "rendering.segment-state.get",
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

    const ControlCatalogEntry* outputAddDescriptor = findDescriptor(catalog, PostRenderingOutputsMessage::MessageId);
    TEST_ASSERT_NOT_NULL(outputAddDescriptor);
    TEST_ASSERT_NOT_NULL(strstr(outputAddDescriptor->requestSchema.c_str(), "Native console print strip output"));
    TEST_ASSERT_NOT_NULL(strstr(outputAddDescriptor->requestSchema.c_str(), "\"title\":\"Output ID\""));
    TEST_ASSERT_NOT_NULL(strstr(outputAddDescriptor->requestSchema.c_str(),
                                "\"description\":\"Unique key used to identify this output configuration.\""));
    TEST_ASSERT_NOT_NULL(strstr(outputAddDescriptor->requestSchema.c_str(), "\"title\":\"Output Type\""));
    TEST_ASSERT_NOT_NULL(strstr(outputAddDescriptor->requestSchema.c_str(), "\"const\":\"print\""));

    const ControlCatalogEntry* segmentStateDescriptor =
        findDescriptor(catalog, GetRenderingSegmentStateMessage::MessageId);
    TEST_ASSERT_NOT_NULL(segmentStateDescriptor);
    TEST_ASSERT_EQUAL_STRING(RenderingSegmentStateSnapshot::JsonSchema.data(),
                             segmentStateDescriptor->responseSchema.c_str());

    const ControlCatalogEntry* outputSnapshotDescriptor = findDescriptor(catalog, GetRenderingOutputMessage::MessageId);
    TEST_ASSERT_NOT_NULL(outputSnapshotDescriptor);
    TEST_ASSERT_NOT_NULL(strstr(outputSnapshotDescriptor->responseSchema.c_str(), "Native console print strip output"));
    TEST_ASSERT_NOT_NULL(strstr(outputSnapshotDescriptor->responseSchema.c_str(), "\"const\":\"print\""));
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
    TEST_ASSERT_EQUAL_STRING("main", std::string(PicoLED::outputKey(snapshot.output)).c_str());
    TEST_ASSERT_TRUE(snapshot.stateVersion > 0);
}

void test_rendering_phase_f_json_query_returns_output_list_payload()
{
    RenderingMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = GetRenderingOutputsMessage::MessageId.data();
    request["correlationId"] = 313;

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    const auto snapshot = parseRenderingOutputsSnapshot(response["payload"].as<JsonObjectConst>());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(snapshot.outputs.size()));
    TEST_ASSERT_EQUAL_STRING("main", std::string(PicoLED::outputKey(snapshot.outputs[0])).c_str());
}

void test_rendering_phase_f_json_query_returns_output_capabilities_payload()
{
    RenderingMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = GetRenderingOutputCapabilitiesMessage::MessageId.data();
    request["correlationId"] = 314;

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    const auto snapshot = parseRenderingOutputCapabilitiesSnapshot(response["payload"].as<JsonObjectConst>());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(snapshot.capabilities.size()));
    TEST_ASSERT_EQUAL_STRING("print", snapshot.capabilities[0].type.c_str());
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
    RUN_TEST(test_rendering_phase_f_messages_use_http_like_ids);
    RUN_TEST(test_rendering_phase_f_typed_dispatch_returns_output_snapshot);
    RUN_TEST(test_rendering_phase_f_typed_dispatch_returns_output_list_snapshot);
    RUN_TEST(test_rendering_phase_f_typed_dispatch_returns_output_capabilities_snapshot);
    RUN_TEST(test_rendering_phase_f_json_dispatch_stages_segment_effect_stage_until_apply);
    RUN_TEST(test_rendering_phase_f_json_dispatch_discard_drops_staged_segment_effect_change);
    RUN_TEST(test_rendering_phase_f_json_dispatch_stages_segment_enabled_change_until_apply);
    RUN_TEST(test_rendering_phase_f_json_dispatch_routes_display_message_and_enqueues_render_work);
    RUN_TEST(test_rendering_phase_f_json_dispatch_reports_missing_output);
    RUN_TEST(test_rendering_phase_f_registration_descriptors_include_all_rendering_messages);
    RUN_TEST(test_rendering_phase_f_json_query_returns_output_snapshot_payload);
    RUN_TEST(test_rendering_phase_f_json_query_returns_output_list_payload);
    RUN_TEST(test_rendering_phase_f_json_query_returns_output_capabilities_payload);
    return UNITY_END();
}

int run_test_a2_rendering_message_phase_f()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}