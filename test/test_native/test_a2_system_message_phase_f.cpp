#include "../support/include/ConsolidatedNativeSuite.h"

#include <string>

#include <unity.h>

#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/RenderingManager.h"
#include "msgbus/MessageBus.h"
#include "msgbus/system/SystemControlMessageRegistration.h"
#include "platform/IRuntimeControlSurface.h"
#include "platform/native/InMemoryRenderCommandQueue.h"
#include "render/RenderTiming.h"

using PicoLED::ConfigurationManager;
using PicoLED::InMemoryRenderCommandQueue;
using PicoLED::RenderingManager;
using PicoLED::registerSystemControlMessages;
using PicoLED::MsgBus::MessageBus;
using PicoLED::MsgBus::Control::ControlCatalogSnapshot;
using PicoLED::MsgBus::Control::GetControlCatalogMessage;
using PicoLED::MsgBus::System::GetSystemGlobalLightMessage;
using PicoLED::MsgBus::System::GetSystemHardwareSnapshotMessage;
using PicoLED::MsgBus::System::GetSystemRuntimeStatusMessage;
using PicoLED::MsgBus::System::parseSystemGlobalLightSnapshot;
using PicoLED::MsgBus::System::parseSystemGlobalLightState;
using PicoLED::MsgBus::System::parseSystemHardwareSnapshot;
using PicoLED::MsgBus::System::parseSystemMutationResponse;
using PicoLED::MsgBus::System::parseSystemRuntimeStatus;
using PicoLED::MsgBus::System::PostSystemGlobalBrightnessMessage;
using PicoLED::MsgBus::System::PostSystemGlobalLightStateMessage;
using PicoLED::MsgBus::System::PostSystemRebootMessage;
using PicoLED::MsgBus::System::PostSystemRuntimeShutdownMessage;
using PicoLED::MsgBus::System::SystemGlobalLightSnapshotJsonSchema;
using PicoLED::MsgBus::System::SystemGlobalLightState;
using PicoLED::MsgBus::System::SystemGlobalLightStateJsonSchema;
using PicoLED::MsgBus::System::SystemMutationResponse;
using PicoLED::MsgBus::System::SystemMutationResponseJsonSchema;
using PicoLED::MsgBus::System::SystemRuntimeStatusJsonSchema;
using PicoLED::RenderCommandBatch;
using PicoLED::RenderCommandType;
using PicoLED::SetGlobalBrightnessRenderCommand;
using PicoLED::SetGlobalLightStateRenderCommand;
using PicoLED::Test::HostFsFixture;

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

const PicoLED::MsgBus::Control::ControlCatalogEntry* findCatalogEntry(const ControlCatalogSnapshot& snapshot,
                                                                      const std::string_view messageId)
{
    for (const auto& entry : snapshot.messages)
    {
        if (entry.messageId == messageId)
        {
            return &entry;
        }
    }

    return nullptr;
}

class SystemMessageFixture
{
  public:
        SystemMessageFixture()
                : configurationManager(filesystemFixture.filesystem(), filesystemFixture.configRoot().c_str()),
                    hardwareManager(configurationManager), renderingManager(configurationManager)
        {
                TEST_ASSERT_TRUE(configurationManager.begin());
                TEST_ASSERT_TRUE(hardwareManager.begin());
                renderingManager.bindRenderCommandQueue(renderCommandQueue);
                TEST_ASSERT_TRUE(renderingManager.begin());
            renderCommandQueue.clear();
                TEST_ASSERT_TRUE(PicoLED::MsgBus::System::registerSystemControlMessages(messageBus, &renderingManager,
                                                    nullptr, &hardwareManager));
        }

        HostFsFixture filesystemFixture{};
        ConfigurationManager configurationManager;
        PicoLED::HardwareManager hardwareManager;
        RenderingManager renderingManager;
        InMemoryRenderCommandQueue renderCommandQueue{};
    MessageBus messageBus;
};

class FakeRuntimeControlSurface : public PicoLED::IRuntimeControlSurface
{
  public:
    [[nodiscard]] PicoLED::RuntimeControlSnapshot getRuntimeControlSnapshot() const override { return snapshot; }

    bool requestOrderlyShutdown() override
    {
        shutdownRequested = true;
        return true;
    }

    PicoLED::RuntimeControlSnapshot snapshot{};
    bool shutdownRequested = false;
};

class BoundSystemMessageFixture
{
  public:
        BoundSystemMessageFixture()
                : configurationManager(filesystemFixture.filesystem(), filesystemFixture.configRoot().c_str()),
                    hardwareManager(configurationManager), renderingManager(configurationManager)
    {
                TEST_ASSERT_TRUE(configurationManager.begin());
                TEST_ASSERT_TRUE(hardwareManager.begin());
                renderingManager.bindRenderCommandQueue(renderCommandQueue);
                TEST_ASSERT_TRUE(renderingManager.begin());
            renderCommandQueue.clear();

        runtimeControl.snapshot.schemaVersion = 2;
        runtimeControl.snapshot.stateVersion = 17;
        runtimeControl.snapshot.lifecycleState = "Running";
        runtimeControl.snapshot.ready = true;
        runtimeControl.snapshot.degraded = false;
        runtimeControl.snapshot.millisecondsPerTick = 20;

                TEST_ASSERT_TRUE(
                                PicoLED::MsgBus::System::registerSystemControlMessages(messageBus, &renderingManager, &runtimeControl, &hardwareManager));
    }

        HostFsFixture filesystemFixture{};
        ConfigurationManager configurationManager;
                PicoLED::HardwareManager hardwareManager;
        RenderingManager renderingManager;
        InMemoryRenderCommandQueue renderCommandQueue{};
    FakeRuntimeControlSurface runtimeControl;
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
    TEST_ASSERT_EQUAL_STRING("system.global-light.get", std::string(GetSystemGlobalLightMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("system.global-brightness.set",
                             std::string(PostSystemGlobalBrightnessMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("system.hardware.get", std::string(GetSystemHardwareSnapshotMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("system.runtime.status.get",
                             std::string(GetSystemRuntimeStatusMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("system.runtime.shutdown",
                             std::string(PostSystemRuntimeShutdownMessage::MessageId).c_str());
}

void test_system_phase_f_hardware_snapshot_returns_pools_and_allocations()
{
    SystemMessageFixture fixture;

    const auto result = fixture.messageBus.dispatch(GetSystemHardwareSnapshotMessage{}, "http", 52, 0);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result->schemaVersion);
    TEST_ASSERT_TRUE(result->resourcePools.size() > 0);
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(result->allocations.size()));
}

void test_system_phase_f_global_light_read_returns_current_power_and_brightness()
{
    SystemMessageFixture fixture;

    TEST_ASSERT_TRUE(fixture.renderingManager.setGlobalLightEnabled(false));
    TEST_ASSERT_TRUE(fixture.renderingManager.setGlobalBrightness(123));
    fixture.renderCommandQueue.clear();

    const auto result = fixture.messageBus.dispatch(GetSystemGlobalLightMessage{}, "http", 51, 0);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result->schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(2, result->stateVersion);
    TEST_ASSERT_EQUAL_STRING("off", result->power.c_str());
    TEST_ASSERT_EQUAL_UINT32(123, result->brightness);
    TEST_ASSERT_EQUAL_UINT32(0, result->brightnessMin);
    TEST_ASSERT_EQUAL_UINT32(PicoLED::Color::MaxComponent, result->brightnessMax);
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
    TEST_ASSERT_FALSE(fixture.renderingManager.globalLightEnabled());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(fixture.renderCommandQueue.count()));

    RenderCommandBatch commands;
    TEST_ASSERT_TRUE(fixture.renderCommandQueue.tryDequeue(commands));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(commands.size()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetGlobalLightState),
                            static_cast<uint8_t>(commands[0]->typeCode()));

    const auto* globalLightCommand = static_cast<const SetGlobalLightStateRenderCommand*>(commands[0].get());
    TEST_ASSERT_FALSE(globalLightCommand->enabled);
}

void test_system_phase_f_json_dispatch_routes_global_brightness_message()
{
    SystemMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = PostSystemGlobalBrightnessMessage::MessageId.data();
    request["correlationId"] = 82;
    JsonObject payloadJson = request["payload"].to<JsonObject>();
    payloadJson["brightness"] = 77;

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_STRING(PostSystemGlobalBrightnessMessage::MessageId.data(), response["messageId"] | "");
    TEST_ASSERT_EQUAL_UINT32(82, response["correlationId"] | 0);

    const auto payload = parseSystemGlobalLightSnapshot(response["payload"].as<JsonObjectConst>());
    TEST_ASSERT_EQUAL_STRING("on", payload.power.c_str());
    TEST_ASSERT_EQUAL_UINT32(77, payload.brightness);
    TEST_ASSERT_EQUAL_UINT32(1, payload.stateVersion);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(fixture.renderCommandQueue.count()));

    RenderCommandBatch commands;
    TEST_ASSERT_TRUE(fixture.renderCommandQueue.tryDequeue(commands));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(commands.size()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetGlobalBrightness),
                            static_cast<uint8_t>(commands[0]->typeCode()));

    const auto* brightnessCommand = static_cast<const SetGlobalBrightnessRenderCommand*>(commands[0].get());
    TEST_ASSERT_EQUAL_UINT32(77, brightnessCommand->brightness);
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

void test_system_phase_f_json_dispatch_rejects_invalid_global_brightness()
{
    SystemMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = PostSystemGlobalBrightnessMessage::MessageId.data();
    request["correlationId"] = 93;
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["brightness"] = static_cast<uint32_t>(PicoLED::Color::MaxComponent) + 1U;

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_FALSE(response["ok"] | true);
    TEST_ASSERT_EQUAL_STRING("MSG_PAYLOAD_INVALID", response["code"] | "");
    TEST_ASSERT_EQUAL_UINT32(93, response["correlationId"] | 0);
}

void test_system_phase_f_runtime_status_defaults_when_runtime_control_is_not_bound()
{
    SystemMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = GetSystemRuntimeStatusMessage::MessageId.data();

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "http");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_STRING(GetSystemRuntimeStatusMessage::MessageId.data(), response["messageId"] | "");

    const auto status = parseSystemRuntimeStatus(response["payload"].as<JsonObjectConst>());
    TEST_ASSERT_EQUAL_UINT32(2, status.schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(0, status.stateVersion);
    TEST_ASSERT_FALSE(status.ready);
    TEST_ASSERT_FALSE(status.degraded);
    TEST_ASSERT_EQUAL_UINT32(PicoLED::Render::RenderTickPeriodMs, status.millisecondsPerTick);
}

void test_system_phase_f_runtime_status_includes_milliseconds_per_tick_from_runtime_control()
{
    BoundSystemMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = GetSystemRuntimeStatusMessage::MessageId.data();

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "http");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);

    const auto status = parseSystemRuntimeStatus(response["payload"].as<JsonObjectConst>());
    TEST_ASSERT_EQUAL_UINT32(2, status.schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(17, status.stateVersion);
    TEST_ASSERT_EQUAL_STRING("Running", status.lifecycleState.c_str());
    TEST_ASSERT_TRUE(status.ready);
    TEST_ASSERT_FALSE(status.degraded);
    TEST_ASSERT_EQUAL_UINT32(20, status.millisecondsPerTick);
}

void test_system_phase_f_runtime_shutdown_without_runtime_control_returns_not_supported()
{
    SystemMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = PostSystemRuntimeShutdownMessage::MessageId.data();

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "http");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_FALSE(response["ok"] | true);
    TEST_ASSERT_EQUAL_STRING("MSG_NOT_SUPPORTED", response["code"] | "");
}

void test_system_phase_f_registration_descriptors_include_ported_messages()
{
    SystemMessageFixture fixture;

    const ControlCatalogSnapshot catalog = dispatchControlCatalogSnapshotForTest(fixture.messageBus);
    const auto* controlCatalogEntry = findCatalogEntry(catalog, "control.catalog.get");
    const auto* globalLightReadEntry = findCatalogEntry(catalog, "system.global-light.get");
    const auto* hardwareEntry = findCatalogEntry(catalog, "system.hardware.get");
    const auto* runtimeStatusEntry = findCatalogEntry(catalog, "system.runtime.status.get");
    const auto* runtimeShutdownEntry = findCatalogEntry(catalog, "system.runtime.shutdown");
    const auto* rebootEntry = findCatalogEntry(catalog, "system.reboot");
    const auto* globalStateEntry = findCatalogEntry(catalog, "system.global-light-state.set");
    const auto* brightnessEntry = findCatalogEntry(catalog, "system.global-brightness.set");

    TEST_ASSERT_EQUAL_UINT32(7, catalog.registrationVersion);
    TEST_ASSERT_EQUAL_UINT32(8, static_cast<uint32_t>(catalog.messages.size()));
    TEST_ASSERT_NOT_NULL(controlCatalogEntry);
    TEST_ASSERT_NOT_NULL(globalLightReadEntry);
    TEST_ASSERT_NOT_NULL(hardwareEntry);
    TEST_ASSERT_NOT_NULL(runtimeStatusEntry);
    TEST_ASSERT_NOT_NULL(runtimeShutdownEntry);
    TEST_ASSERT_NOT_NULL(rebootEntry);
    TEST_ASSERT_NOT_NULL(globalStateEntry);
    TEST_ASSERT_NOT_NULL(brightnessEntry);

    const auto* catalogHttpBinding = findBinding(*controlCatalogEntry, "http");
    const auto* catalogWebsocketBinding = findBinding(*controlCatalogEntry, "websocket.rpc");
    TEST_ASSERT_NULL(catalogHttpBinding);
    TEST_ASSERT_NULL(catalogWebsocketBinding);

    TEST_ASSERT_EQUAL_STRING("system.global-light.get", globalLightReadEntry->messageId.c_str());
    TEST_ASSERT_EQUAL_STRING(SystemGlobalLightSnapshotJsonSchema.data(), globalLightReadEntry->responseSchema.c_str());
    const auto* globalLightReadHttpBinding = findBinding(*globalLightReadEntry, "http");
    const auto* globalLightReadWebsocketBinding = findBinding(*globalLightReadEntry, "websocket.rpc");
    TEST_ASSERT_NOT_NULL(globalLightReadHttpBinding);
    TEST_ASSERT_NOT_NULL(globalLightReadWebsocketBinding);
    TEST_ASSERT_EQUAL_STRING("rest.GET", globalLightReadHttpBinding->bindingKind.c_str());
    TEST_ASSERT_EQUAL_STRING("/system/global-light", globalLightReadHttpBinding->addressTemplate.c_str());

    TEST_ASSERT_EQUAL_STRING("system.hardware.get", hardwareEntry->messageId.c_str());
    TEST_ASSERT_EQUAL_STRING(PicoLED::MsgBus::System::SystemHardwareSnapshotJsonSchema.data(),
                             hardwareEntry->responseSchema.c_str());
    const auto* hardwareHttpBinding = findBinding(*hardwareEntry, "http");
    const auto* hardwareWebsocketBinding = findBinding(*hardwareEntry, "websocket.rpc");
    TEST_ASSERT_NOT_NULL(hardwareHttpBinding);
    TEST_ASSERT_NOT_NULL(hardwareWebsocketBinding);
    TEST_ASSERT_EQUAL_STRING("rest.GET", hardwareHttpBinding->bindingKind.c_str());
    TEST_ASSERT_EQUAL_STRING("/system/hardware", hardwareHttpBinding->addressTemplate.c_str());

    TEST_ASSERT_EQUAL_STRING("system.runtime.status.get", runtimeStatusEntry->messageId.c_str());
    TEST_ASSERT_EQUAL_STRING(SystemRuntimeStatusJsonSchema.data(), runtimeStatusEntry->responseSchema.c_str());
    const auto* runtimeStatusHttpBinding = findBinding(*runtimeStatusEntry, "http");
    const auto* runtimeStatusWebsocketBinding = findBinding(*runtimeStatusEntry, "websocket.rpc");
    TEST_ASSERT_NOT_NULL(runtimeStatusHttpBinding);
    TEST_ASSERT_NOT_NULL(runtimeStatusWebsocketBinding);
    TEST_ASSERT_EQUAL_STRING("rest.GET", runtimeStatusHttpBinding->bindingKind.c_str());
    TEST_ASSERT_EQUAL_STRING("/system/runtime/status", runtimeStatusHttpBinding->addressTemplate.c_str());

    TEST_ASSERT_EQUAL_STRING("system.runtime.shutdown", runtimeShutdownEntry->messageId.c_str());
    TEST_ASSERT_EQUAL_STRING(SystemMutationResponseJsonSchema.data(), runtimeShutdownEntry->responseSchema.c_str());
    const auto* runtimeShutdownHttpBinding = findBinding(*runtimeShutdownEntry, "http");
    const auto* runtimeShutdownWebsocketBinding = findBinding(*runtimeShutdownEntry, "websocket.rpc");
    TEST_ASSERT_NOT_NULL(runtimeShutdownHttpBinding);
    TEST_ASSERT_NOT_NULL(runtimeShutdownWebsocketBinding);
    TEST_ASSERT_EQUAL_STRING("rest.POST", runtimeShutdownHttpBinding->bindingKind.c_str());
    TEST_ASSERT_EQUAL_STRING("/system/runtime/shutdown", runtimeShutdownHttpBinding->addressTemplate.c_str());

    TEST_ASSERT_TRUE(rebootEntry->requestSchema.empty());
    TEST_ASSERT_EQUAL_STRING("system.reboot", rebootEntry->messageId.c_str());
    TEST_ASSERT_EQUAL_STRING(SystemMutationResponseJsonSchema.data(), rebootEntry->responseSchema.c_str());
    const auto* rebootHttpBinding = findBinding(*rebootEntry, "http");
    const auto* rebootWebsocketBinding = findBinding(*rebootEntry, "websocket.rpc");
    TEST_ASSERT_NOT_NULL(rebootHttpBinding);
    TEST_ASSERT_NOT_NULL(rebootWebsocketBinding);
    TEST_ASSERT_EQUAL_STRING("rest.POST", rebootHttpBinding->bindingKind.c_str());
    TEST_ASSERT_EQUAL_STRING("/system/reboot", rebootHttpBinding->addressTemplate.c_str());

    TEST_ASSERT_EQUAL_STRING("system.global-light-state.set", globalStateEntry->messageId.c_str());
    const auto* globalStateHttpBinding = findBinding(*globalStateEntry, "http");
    const auto* globalStateWebsocketBinding = findBinding(*globalStateEntry, "websocket.rpc");
    TEST_ASSERT_NOT_NULL(globalStateHttpBinding);
    TEST_ASSERT_NOT_NULL(globalStateWebsocketBinding);
    TEST_ASSERT_EQUAL_STRING("rest.POST", globalStateHttpBinding->bindingKind.c_str());
    TEST_ASSERT_EQUAL_STRING("/system/global-light-state", globalStateHttpBinding->addressTemplate.c_str());
    TEST_ASSERT_EQUAL_STRING(SystemGlobalLightStateJsonSchema.data(), globalStateEntry->responseSchema.c_str());

    TEST_ASSERT_EQUAL_STRING("system.global-brightness.set", brightnessEntry->messageId.c_str());
    TEST_ASSERT_EQUAL_STRING(SystemGlobalLightSnapshotJsonSchema.data(), brightnessEntry->responseSchema.c_str());
    const auto* brightnessHttpBinding = findBinding(*brightnessEntry, "http");
    const auto* brightnessWebsocketBinding = findBinding(*brightnessEntry, "websocket.rpc");
    TEST_ASSERT_NOT_NULL(brightnessHttpBinding);
    TEST_ASSERT_NOT_NULL(brightnessWebsocketBinding);
    TEST_ASSERT_EQUAL_STRING("rest.POST", brightnessHttpBinding->bindingKind.c_str());
    TEST_ASSERT_EQUAL_STRING("/system/global-brightness", brightnessHttpBinding->addressTemplate.c_str());
}

void test_system_phase_f_json_query_returns_hardware_snapshot_payload()
{
    SystemMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = GetSystemHardwareSnapshotMessage::MessageId.data();
    request["correlationId"] = 94;

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "http");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    const auto snapshot = parseSystemHardwareSnapshot(response["payload"].as<JsonObjectConst>());
    TEST_ASSERT_TRUE(snapshot.resourcePools.size() > 0);
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(snapshot.allocations.size()));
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
    RUN_TEST(test_system_phase_f_global_light_read_returns_current_power_and_brightness);
    RUN_TEST(test_system_phase_f_hardware_snapshot_returns_pools_and_allocations);
    RUN_TEST(test_system_phase_f_typed_dispatch_returns_mutation_response);

    RUN_TEST(test_system_phase_f_json_dispatch_routes_global_light_state_message);
    RUN_TEST(test_system_phase_f_json_dispatch_routes_global_brightness_message);
    RUN_TEST(test_system_phase_f_json_dispatch_rejects_invalid_global_light_state);
    RUN_TEST(test_system_phase_f_json_dispatch_rejects_invalid_global_brightness);
    RUN_TEST(test_system_phase_f_runtime_status_defaults_when_runtime_control_is_not_bound);
    RUN_TEST(test_system_phase_f_runtime_status_includes_milliseconds_per_tick_from_runtime_control);
    RUN_TEST(test_system_phase_f_runtime_shutdown_without_runtime_control_returns_not_supported);
    RUN_TEST(test_system_phase_f_registration_descriptors_include_ported_messages);
    RUN_TEST(test_system_phase_f_json_query_returns_hardware_snapshot_payload);
    return UNITY_END();
}

int run_test_a2_system_message_phase_f()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}