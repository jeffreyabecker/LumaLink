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
using PicoLED::ConfiguredRenderSegmentState;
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
using PicoLED::MsgBus::Rendering::DeleteRenderingSegmentStateMessage;
using PicoLED::MsgBus::Rendering::GetRenderingOutputCapabilitiesMessage;
using PicoLED::MsgBus::Rendering::GetRenderingOutputMessage;
using PicoLED::MsgBus::Rendering::GetRenderingOutputsMessage;
using PicoLED::MsgBus::Rendering::GetRenderingSegmentDefinitionMessage;
using PicoLED::MsgBus::Rendering::GetRenderingSegmentsOverviewMessage;
using PicoLED::MsgBus::Rendering::GetRenderingSegmentStateMessage;
using PicoLED::MsgBus::Rendering::GetRenderingSegmentStatesMessage;
using PicoLED::MsgBus::Rendering::parseRenderingMutationResponse;
using PicoLED::MsgBus::Rendering::parseRenderingOutputCapabilitiesSnapshot;
using PicoLED::MsgBus::Rendering::parseRenderingOutputSnapshot;
using PicoLED::MsgBus::Rendering::parseRenderingOutputsSnapshot;
using PicoLED::MsgBus::Rendering::parseRenderingSegmentsOverviewSnapshot;
using PicoLED::MsgBus::Rendering::parseRenderingSegmentStateSnapshot;
using PicoLED::MsgBus::Rendering::parseRenderingSegmentStatesSnapshot;
using PicoLED::MsgBus::Rendering::PostRenderingApplyMessage;
using PicoLED::MsgBus::Rendering::PostRenderingDiscardMessage;
using PicoLED::MsgBus::Rendering::PostRenderingOutputsMessage;
using PicoLED::MsgBus::Rendering::PutRenderingSegmentStateDisplayMessage;
using PicoLED::MsgBus::Rendering::PutRenderingSegmentStateEffectStageMessage;
using PicoLED::MsgBus::Rendering::PutRenderingSegmentStateEnabledMessage;
using PicoLED::MsgBus::Rendering::PutRenderingSegmentStateMessage;
using PicoLED::MsgBus::Rendering::registerRenderingMessages;
using PicoLED::MsgBus::Rendering::RenderingMutationResponse;
using PicoLED::MsgBus::Rendering::RenderingOutputSnapshot;
using PicoLED::MsgBus::Rendering::RenderingSegmentStateSnapshot;
using PicoLED::Render::BaseEffectPtr;
using PicoLED::Render::EffectRegistration;
using PicoLED::Test::HostFsFixture;

namespace
{

[[nodiscard]] PicoLED::OutputDefinition makeOutputConfig(const char* key = "main", const uint32_t length = 24,
                                                         const uint8_t pin = 2)
{
    return PicoLED::Test::makeStripOutputDefinition({
        .key = key,
        .type = "print",
        .length = length,
        .pin = pin,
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
        ConfiguredRenderSegmentState segment;
        segment.segmentKey = "front";
        TEST_ASSERT_TRUE(renderingManager.upsertSegment(std::move(segment)));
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
    TEST_ASSERT_EQUAL_STRING("rendering.segment-states.get",
                             std::string(GetRenderingSegmentStatesMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("rendering.segments.overview.get",
                             std::string(GetRenderingSegmentsOverviewMessage::MessageId).c_str());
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

void test_rendering_phase_f_typed_dispatch_returns_active_segment_states_snapshot()
{
    RenderingMessageFixture fixture;

    const auto result = fixture.messageBus.dispatch(GetRenderingSegmentStatesMessage{}, "http", 315, 55);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result->schemaVersion);
    TEST_ASSERT_TRUE(result->stateVersion > 0);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(result->segments.size()));
    TEST_ASSERT_EQUAL_STRING("main", result->segments[0].segmentKey.c_str());
    TEST_ASSERT_EQUAL_STRING("front", result->segments[1].segmentKey.c_str());
}

void test_rendering_phase_f_typed_dispatch_returns_segment_overview_snapshot()
{
    RenderingMessageFixture fixture;

    const auto result = fixture.messageBus.dispatch(GetRenderingSegmentsOverviewMessage{}, "http", 316, 56);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result->schemaVersion);
    TEST_ASSERT_TRUE(result->stateVersion > 0);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(result->segments.size()));
    TEST_ASSERT_EQUAL_STRING("main", result->segments[0].segment.key.c_str());
    TEST_ASSERT_TRUE(result->segments[0].active);
    TEST_ASSERT_TRUE(result->segments[0].activeState.has_value());
    TEST_ASSERT_EQUAL_STRING("front", result->segments[1].segment.key.c_str());
    TEST_ASSERT_TRUE(result->segments[1].active);
    TEST_ASSERT_TRUE(result->segments[1].activeState.has_value());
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

    const auto stagedQuery =
        fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "front"}, "http", 310, 52);
    TEST_ASSERT_TRUE(stagedQuery.has_value());
    TEST_ASSERT_TRUE(stagedQuery->segment.enabled);

    const auto applyResult = fixture.messageBus.dispatch(PostRenderingApplyMessage{}, "http", 311, 53);
    TEST_ASSERT_TRUE(applyResult.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, fixture.renderCommandQueue.count());

    const auto appliedQuery =
        fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "front"}, "http", 312, 54);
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

void test_rendering_phase_f_output_add_auto_creates_disabled_segment_catalog_entry()
{
    RenderingMessageFixture fixture;

    const auto mutation = fixture.messageBus.dispatch(
        PostRenderingOutputsMessage{.output = makeOutputConfig("accent", 9, 3)}, "http", 320, 60);

    TEST_ASSERT_TRUE(mutation.has_value());

    const auto segmentDefinition =
        fixture.messageBus.dispatch(GetRenderingSegmentDefinitionMessage{.segmentKey = "accent"}, "http", 321, 61);
    TEST_ASSERT_TRUE(segmentDefinition.has_value());
    TEST_ASSERT_EQUAL_STRING("accent", segmentDefinition->segment.key.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(segmentDefinition->segment.runs.size()));
    TEST_ASSERT_EQUAL_STRING("accent", segmentDefinition->segment.runs[0].outputKey.c_str());
    TEST_ASSERT_EQUAL_UINT32(9, segmentDefinition->segment.runs[0].physicalLength);

    const auto segmentState =
        fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "accent"}, "http", 322, 62);
    TEST_ASSERT_TRUE(segmentState.has_value());
    TEST_ASSERT_FALSE(segmentState->segment.enabled);
}

void test_rendering_phase_f_output_update_does_not_auto_create_output_backed_segment_for_existing_output()
{
    RenderingMessageFixture fixture;

    TEST_ASSERT_TRUE(fixture.renderingManager.removeSegmentDefinition("main"));

    const auto removedAutoSegmentDefinition =
        fixture.messageBus.dispatch(GetRenderingSegmentDefinitionMessage{.segmentKey = "main"}, "http", 323, 63);
    TEST_ASSERT_FALSE(removedAutoSegmentDefinition.has_value());

    const auto removedAutoSegmentState =
        fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "main"}, "http", 324, 64);
    TEST_ASSERT_FALSE(removedAutoSegmentState.has_value());

    const auto mutation = fixture.messageBus.dispatch(
        PostRenderingOutputsMessage{.output = makeOutputConfig("main", 30, 4)}, "http", 325, 65);

    TEST_ASSERT_TRUE(mutation.has_value());

    const auto outputSnapshot =
        fixture.messageBus.dispatch(GetRenderingOutputMessage{.outputKey = "main"}, "http", 326, 66);
    TEST_ASSERT_TRUE(outputSnapshot.has_value());
    TEST_ASSERT_EQUAL_UINT32(30, outputSnapshot->output.document.as<JsonObjectConst>()["len"] | 0U);

    const auto autoSegmentDefinition =
        fixture.messageBus.dispatch(GetRenderingSegmentDefinitionMessage{.segmentKey = "main"}, "http", 327, 67);
    TEST_ASSERT_FALSE(autoSegmentDefinition.has_value());

    const auto autoSegmentState =
        fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "main"}, "http", 328, 68);
    TEST_ASSERT_FALSE(autoSegmentState.has_value());

    const auto preservedSegmentDefinition =
        fixture.messageBus.dispatch(GetRenderingSegmentDefinitionMessage{.segmentKey = "front"}, "http", 329, 69);
    TEST_ASSERT_TRUE(preservedSegmentDefinition.has_value());
    TEST_ASSERT_EQUAL_STRING("main", preservedSegmentDefinition->segment.runs[0].outputKey.c_str());
}

void test_rendering_phase_f_segment_state_remove_deactivates_catalog_backed_segment()
{
    RenderingMessageFixture fixture;

    const auto stagedRemove =
        fixture.messageBus.dispatch(DeleteRenderingSegmentStateMessage{.segmentKey = "front"}, "http", 323, 63);
    TEST_ASSERT_TRUE(stagedRemove.has_value());

    const auto committedBeforeApply =
        fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "front"}, "http", 324, 64);
    TEST_ASSERT_TRUE(committedBeforeApply.has_value());

    const auto applyResult = fixture.messageBus.dispatch(PostRenderingApplyMessage{}, "http", 325, 65);
    TEST_ASSERT_TRUE(applyResult.has_value());

    const auto removedState =
        fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "front"}, "http", 326, 66);
    TEST_ASSERT_FALSE(removedState.has_value());

    const auto preservedDefinition =
        fixture.messageBus.dispatch(GetRenderingSegmentDefinitionMessage{.segmentKey = "front"}, "http", 327, 67);
    TEST_ASSERT_TRUE(preservedDefinition.has_value());
}

void test_rendering_phase_f_catalog_only_segment_definition_stays_inactive_across_restart()
{
    HostFsFixture filesystemFixture;
    {
        ConfigurationManager configurationManager(filesystemFixture.filesystem(),
                                                  filesystemFixture.configRoot().c_str());
        RenderingManager renderingManager(configurationManager);
        OutputFactory outputFactory;
        EffectManager effectManager;
        InMemoryRenderCommandQueue renderCommandQueue;
        ServiceRegistry services;
        NativeModule nativeModule;

        TEST_ASSERT_TRUE(configurationManager.begin());
        services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
        TEST_ASSERT_TRUE(nativeModule.initialize(services));
        renderingManager.bindEffectManager(effectManager);
        renderingManager.bindOutputFactory(outputFactory);
        renderingManager.bindRenderCommandQueue(renderCommandQueue);
        TEST_ASSERT_TRUE(renderingManager.begin());
        TEST_ASSERT_TRUE(renderingManager.addOutput(makeOutputConfig()));
        TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(makeSegmentDefinition()));

        TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderingManager.configuredSegments().size()));
        TEST_ASSERT_EQUAL_STRING("main", renderingManager.configuredSegments()[0].segmentKey.c_str());
    }

    ConfigurationManager restartedConfigurationManager(filesystemFixture.filesystem(),
                                                       filesystemFixture.configRoot().c_str());
    RenderingManager restartedManager(restartedConfigurationManager);
    OutputFactory restartedOutputFactory;
    EffectManager restartedEffectManager;
    InMemoryRenderCommandQueue restartedRenderCommandQueue;
    ServiceRegistry restartedServices;
    NativeModule restartedNativeModule;

    TEST_ASSERT_TRUE(restartedConfigurationManager.begin());
    restartedServices.set(ServiceRegistry::OutputFactoryServiceTag, &restartedOutputFactory);
    TEST_ASSERT_TRUE(restartedNativeModule.initialize(restartedServices));
    restartedManager.bindEffectManager(restartedEffectManager);
    restartedManager.bindOutputFactory(restartedOutputFactory);
    restartedManager.bindRenderCommandQueue(restartedRenderCommandQueue);
    TEST_ASSERT_TRUE(restartedManager.begin());

    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(restartedManager.segmentConfig().segments.size()));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(restartedManager.configuredSegments().size()));
    TEST_ASSERT_EQUAL_STRING("main", restartedManager.configuredSegments()[0].segmentKey.c_str());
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

void test_rendering_phase_f_segment_state_parser_ignores_legacy_effect_and_overlay_fields()
{
    JsonDocument document;
    JsonObject segmentJson = document.to<JsonObject>();
    segmentJson["seg"] = "front";
    segmentJson["en"] = true;
    segmentJson["rm"] = "effect";
    segmentJson["pal"] = "palette.test";
    segmentJson["pp"].to<JsonArray>();
    segmentJson["eid"] = "effects.test.wave";
    segmentJson["ep"].to<JsonArray>();
    segmentJson["oid"] = "effects.test.overlay";
    segmentJson["op"].to<JsonArray>();

    const auto parsed =
        PicoLED::MsgBus::Rendering::Detail::parseSegmentRenderStateConfig(document.as<JsonObjectConst>());

    TEST_ASSERT_EQUAL_STRING("front", parsed.segmentKey.c_str());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(parsed.effectStages.size()));

    JsonDocument encodedDocument;
    JsonObject encodedJson = encodedDocument.to<JsonObject>();
    PicoLED::MsgBus::Rendering::Detail::writeSegmentRenderStateConfig(encodedJson, parsed);

    TEST_ASSERT_TRUE(encodedJson["stg"].is<JsonArrayConst>());
    TEST_ASSERT_EQUAL_UINT32(0, encodedJson["stg"].as<JsonArrayConst>().size());
    TEST_ASSERT_TRUE(encodedJson["eid"].isNull());
    TEST_ASSERT_TRUE(encodedJson["ep"].isNull());
    TEST_ASSERT_TRUE(encodedJson["oid"].isNull());
    TEST_ASSERT_TRUE(encodedJson["op"].isNull());
}

void test_rendering_phase_f_registration_descriptors_include_all_rendering_messages()
{
    RenderingMessageFixture fixture;

    const ControlCatalogSnapshot catalog = dispatchControlCatalogSnapshotForTest(fixture.messageBus);

    TEST_ASSERT_EQUAL_UINT32(22, catalog.registrationVersion);
    TEST_ASSERT_EQUAL_UINT32(23, static_cast<uint32_t>(catalog.messages.size()));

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
        "rendering.segment-states.get",
        "rendering.segments.overview.get",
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

void test_rendering_phase_f_json_delete_missing_segment_definition_reports_not_found()
{
    RenderingMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = PicoLED::MsgBus::Rendering::DeleteRenderingSegmentDefinitionMessage::MessageId.data();
    request["correlationId"] = 319;
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["segmentKey"] = "seg0";

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_FALSE(response["ok"] | true);
    TEST_ASSERT_EQUAL_UINT32(319, response["correlationId"] | 0);
    TEST_ASSERT_EQUAL_STRING("RENDERING_SEGMENT_NOT_FOUND", response["code"] | "");
    TEST_ASSERT_EQUAL_STRING("Requested segment definition was not found", response["message"] | "");
}

void test_rendering_phase_f_json_upsert_missing_segment_definition_reports_not_found()
{
    RenderingMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = PutRenderingSegmentStateMessage::MessageId.data();
    request["correlationId"] = 320;
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["segmentKey"] = "seg0";

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_FALSE(response["ok"] | true);
    TEST_ASSERT_EQUAL_UINT32(320, response["correlationId"] | 0);
    TEST_ASSERT_EQUAL_STRING("RENDERING_SEGMENT_NOT_FOUND", response["code"] | "");
    TEST_ASSERT_EQUAL_STRING("Requested segment definition was not found", response["message"] | "");
}

void test_rendering_phase_f_json_upsert_existing_active_segment_is_idempotent()
{
    RenderingMessageFixture fixture;

    JsonDocument upsertRequestDocument;
    JsonObject upsertRequest = upsertRequestDocument.to<JsonObject>();
    upsertRequest["messageId"] = PutRenderingSegmentStateMessage::MessageId.data();
    upsertRequest["correlationId"] = 321;
    JsonObject upsertPayload = upsertRequest["payload"].to<JsonObject>();
    upsertPayload["segmentKey"] = "front";

    const JsonDocument upsertResponseDocument =
        fixture.messageBus.dispatchToJsonDocument(upsertRequestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst upsertResponse = upsertResponseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(upsertResponse["ok"] | false);
    TEST_ASSERT_EQUAL_UINT32(321, upsertResponse["correlationId"] | 0);

    JsonDocument applyRequestDocument;
    JsonObject applyRequest = applyRequestDocument.to<JsonObject>();
    applyRequest["messageId"] = PostRenderingApplyMessage::MessageId.data();
    applyRequest["correlationId"] = 322;
    applyRequest["payload"].to<JsonObject>();

    const JsonDocument applyResponseDocument =
        fixture.messageBus.dispatchToJsonDocument(applyRequestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst applyResponse = applyResponseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(applyResponse["ok"] | false);
    TEST_ASSERT_EQUAL_UINT32(322, applyResponse["correlationId"] | 0);
}

void test_rendering_phase_f_segment_state_remove_is_idempotent_while_staged()
{
    RenderingMessageFixture fixture;

    const auto firstRemove =
        fixture.messageBus.dispatch(DeleteRenderingSegmentStateMessage{.segmentKey = "front"}, "http", 330, 70);
    TEST_ASSERT_TRUE(firstRemove.has_value());

    const auto repeatedRemove =
        fixture.messageBus.dispatch(DeleteRenderingSegmentStateMessage{.segmentKey = "front"}, "http", 331, 71);
    TEST_ASSERT_TRUE(repeatedRemove.has_value());

    const auto committedBeforeApply =
        fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "front"}, "http", 332, 72);
    TEST_ASSERT_TRUE(committedBeforeApply.has_value());

    const auto applyResult = fixture.messageBus.dispatch(PostRenderingApplyMessage{}, "http", 333, 73);
    TEST_ASSERT_TRUE(applyResult.has_value());

    const auto committedAfterApply =
        fixture.messageBus.dispatch(GetRenderingSegmentStateMessage{.segmentKey = "front"}, "http", 334, 74);
    TEST_ASSERT_FALSE(committedAfterApply.has_value());
}

void test_rendering_phase_f_json_query_returns_active_segment_states_payload()
{
    RenderingMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = GetRenderingSegmentStatesMessage::MessageId.data();
    request["correlationId"] = 317;

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    const auto snapshot = parseRenderingSegmentStatesSnapshot(response["payload"].as<JsonObjectConst>());
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(snapshot.segments.size()));
    TEST_ASSERT_EQUAL_STRING("main", snapshot.segments[0].segmentKey.c_str());
    TEST_ASSERT_EQUAL_STRING("front", snapshot.segments[1].segmentKey.c_str());
}

void test_rendering_phase_f_json_query_returns_segments_overview_payload()
{
    RenderingMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = GetRenderingSegmentsOverviewMessage::MessageId.data();
    request["correlationId"] = 318;

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    const auto snapshot = parseRenderingSegmentsOverviewSnapshot(response["payload"].as<JsonObjectConst>());
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(snapshot.segments.size()));
    TEST_ASSERT_EQUAL_STRING("main", snapshot.segments[0].segment.key.c_str());
    TEST_ASSERT_TRUE(snapshot.segments[0].active);
    TEST_ASSERT_TRUE(snapshot.segments[0].activeState.has_value());
    TEST_ASSERT_EQUAL_STRING("front", snapshot.segments[1].segment.key.c_str());
    TEST_ASSERT_TRUE(snapshot.segments[1].active);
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
    RUN_TEST(test_rendering_phase_f_typed_dispatch_returns_active_segment_states_snapshot);
    RUN_TEST(test_rendering_phase_f_typed_dispatch_returns_segment_overview_snapshot);
    RUN_TEST(test_rendering_phase_f_typed_dispatch_returns_output_list_snapshot);
    RUN_TEST(test_rendering_phase_f_typed_dispatch_returns_output_capabilities_snapshot);
    RUN_TEST(test_rendering_phase_f_json_dispatch_stages_segment_effect_stage_until_apply);
    RUN_TEST(test_rendering_phase_f_json_dispatch_discard_drops_staged_segment_effect_change);
    RUN_TEST(test_rendering_phase_f_json_dispatch_stages_segment_enabled_change_until_apply);
    RUN_TEST(test_rendering_phase_f_json_dispatch_routes_display_message_and_enqueues_render_work);
    RUN_TEST(test_rendering_phase_f_output_add_auto_creates_disabled_segment_catalog_entry);
    RUN_TEST(test_rendering_phase_f_output_update_does_not_auto_create_output_backed_segment_for_existing_output);
    RUN_TEST(test_rendering_phase_f_segment_state_remove_deactivates_catalog_backed_segment);
    RUN_TEST(test_rendering_phase_f_catalog_only_segment_definition_stays_inactive_across_restart);
    RUN_TEST(test_rendering_phase_f_json_dispatch_reports_missing_output);
    RUN_TEST(test_rendering_phase_f_segment_state_parser_ignores_legacy_effect_and_overlay_fields);
    RUN_TEST(test_rendering_phase_f_registration_descriptors_include_all_rendering_messages);
    RUN_TEST(test_rendering_phase_f_json_query_returns_output_snapshot_payload);
    RUN_TEST(test_rendering_phase_f_json_query_returns_output_list_payload);
    RUN_TEST(test_rendering_phase_f_json_query_returns_output_capabilities_payload);
    RUN_TEST(test_rendering_phase_f_json_delete_missing_segment_definition_reports_not_found);
    RUN_TEST(test_rendering_phase_f_json_upsert_missing_segment_definition_reports_not_found);
    RUN_TEST(test_rendering_phase_f_json_upsert_existing_active_segment_is_idempotent);
    RUN_TEST(test_rendering_phase_f_segment_state_remove_is_idempotent_while_staged);
    RUN_TEST(test_rendering_phase_f_json_query_returns_active_segment_states_payload);
    RUN_TEST(test_rendering_phase_f_json_query_returns_segments_overview_payload);
    return UNITY_END();
}

int run_test_a2_rendering_message_phase_f()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}