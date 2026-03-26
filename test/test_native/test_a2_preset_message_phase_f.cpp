#include "../support/include/ConsolidatedNativeSuite.h"

#include <algorithm>
#include <string>

#include <ArduinoJson.h>
#include <unity.h>

#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/PresetValueStore.h"
#include "msgbus/MessageBus.h"
#include "msgbus/control/ControlCatalogMessages.h"
#include "msgbus/presets/PresetValueMessageRegistration.h"
#include "msgbus/presets/PresetValueMessages.h"

using PicoLED::ConfigurationManager;
using PicoLED::PresetValueStore;
using PicoLED::MsgBus::MessageBus;
using PicoLED::MsgBus::Control::ControlCatalogEntry;
using PicoLED::MsgBus::Control::ControlCatalogSnapshot;
using PicoLED::MsgBus::Control::GetControlCatalogMessage;
using PicoLED::MsgBus::Presets::GetPresetKeysMessage;
using PicoLED::MsgBus::Presets::GetPresetValueMessage;
using PicoLED::MsgBus::Presets::parsePresetMutationResponse;
using PicoLED::MsgBus::Presets::parsePresetValueSnapshot;
using PicoLED::MsgBus::Presets::PresetKeysSnapshot;
using PicoLED::MsgBus::Presets::PresetValueSnapshot;
using PicoLED::MsgBus::Presets::registerPresetValueMessages;
using PicoLED::MsgBus::Presets::RemovePresetValueMessage;
using PicoLED::MsgBus::Presets::SetPresetValueMessage;
using PicoLED::Test::HostFsFixture;

namespace
{

class PresetMessageFixture
{
  public:
    PresetMessageFixture()
        : configurationManager(filesystemFixture.filesystem(), filesystemFixture.configRoot().c_str()),
          presetValueStore(configurationManager)
    {
        TEST_ASSERT_TRUE(configurationManager.begin());
        TEST_ASSERT_TRUE(presetValueStore.begin());
        TEST_ASSERT_TRUE(PicoLED::MsgBus::Presets::registerPresetValueMessages(messageBus, presetValueStore));
    }

    HostFsFixture filesystemFixture{};
    ConfigurationManager configurationManager;
    PresetValueStore presetValueStore;
    MessageBus messageBus;
};

[[nodiscard]] ControlCatalogSnapshot dispatchControlCatalogSnapshotForTest(const MessageBus& bus)
{
    const auto result = bus.dispatch(GetControlCatalogMessage{}, "test");
    TEST_ASSERT_TRUE(result.has_value());
    return result.value();
}

[[nodiscard]] const ControlCatalogEntry* findCatalogEntry(const ControlCatalogSnapshot& snapshot,
                                                          const std::string_view messageId)
{
    const auto iterator =
        std::find_if(snapshot.messages.begin(), snapshot.messages.end(),
                     [messageId](const ControlCatalogEntry& entry) { return entry.messageId == messageId; });
    if (iterator == snapshot.messages.end())
    {
        return nullptr;
    }

    return &(*iterator);
}

void test_preset_phase_f_messages_use_http_like_ids()
{
    TEST_ASSERT_EQUAL_STRING("get /presets/keys", std::string(GetPresetKeysMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("get /presets/value", std::string(GetPresetValueMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("put /presets/value", std::string(SetPresetValueMessage::MessageId).c_str());
    TEST_ASSERT_EQUAL_STRING("delete /presets/value", std::string(RemovePresetValueMessage::MessageId).c_str());
}

void test_preset_phase_f_typed_dispatch_returns_keys_and_values()
{
    PresetMessageFixture fixture;
    TEST_ASSERT_TRUE(fixture.presetValueStore.setValueJson("rooms/living/movie-night",
                                                           R"json({"scene":"movie-night","brightness":24})json"));

    const auto keysResult = fixture.messageBus.dispatch(GetPresetKeysMessage{}, "http", 501, 10);
    TEST_ASSERT_TRUE(keysResult.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, keysResult->schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(1, keysResult->stateVersion);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(keysResult->keys.size()));
    TEST_ASSERT_EQUAL_STRING("rooms/living/movie-night", keysResult->keys[0].c_str());

    const auto valueResult =
        fixture.messageBus.dispatch(GetPresetValueMessage{.presetKey = "rooms/living/movie-night"}, "http", 502, 11);
    TEST_ASSERT_TRUE(valueResult.has_value());
    TEST_ASSERT_TRUE(valueResult->found);
    TEST_ASSERT_EQUAL_STRING("rooms/living/movie-night", valueResult->key.c_str());
    TEST_ASSERT_EQUAL_STRING(R"json({"scene":"movie-night","brightness":24})json", valueResult->valueJson.c_str());
}

void test_preset_phase_f_json_dispatch_serializes_and_reads_object_values()
{
    PresetMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = SetPresetValueMessage::MessageId.data();
    request["correlationId"] = 601;
    JsonObject payload = request["payload"].to<JsonObject>();
    payload["key"] = "lab/workbench-test";
    JsonObject value = payload["value"].to<JsonObject>();
    value["mode"] = "test";
    value["enabled"] = true;

    const JsonDocument setResponse =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst setEnvelope = setResponse.as<JsonObjectConst>();
    TEST_ASSERT_TRUE(setEnvelope["ok"] | false);
    TEST_ASSERT_EQUAL_UINT32(601, setEnvelope["correlationId"] | 0);

    const auto mutation = parsePresetMutationResponse(setEnvelope["payload"].as<JsonObjectConst>());
    TEST_ASSERT_EQUAL_UINT32(1, mutation.stateVersion);
    TEST_ASSERT_EQUAL_STRING("lab/workbench-test", mutation.key.c_str());

    JsonDocument getRequestDocument;
    JsonObject getRequest = getRequestDocument.to<JsonObject>();
    getRequest["messageId"] = GetPresetValueMessage::MessageId.data();
    getRequest["correlationId"] = 602;
    JsonObject getPayload = getRequest["payload"].to<JsonObject>();
    getPayload["presetKey"] = "lab/workbench-test";

    const JsonDocument getResponse =
        fixture.messageBus.dispatchToJsonDocument(getRequestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst getEnvelope = getResponse.as<JsonObjectConst>();
    TEST_ASSERT_TRUE(getEnvelope["ok"] | false);

    const JsonObjectConst resultPayload = getEnvelope["payload"].as<JsonObjectConst>();
    const auto snapshot = parsePresetValueSnapshot(resultPayload);
    TEST_ASSERT_TRUE(snapshot.found);
    TEST_ASSERT_EQUAL_STRING("lab/workbench-test", snapshot.key.c_str());

    const JsonObjectConst valueObject = resultPayload["value"].as<JsonObjectConst>();
    TEST_ASSERT_EQUAL_STRING("test", valueObject["mode"] | "");
    TEST_ASSERT_TRUE(valueObject["enabled"] | false);
}

void test_preset_phase_f_registration_descriptors_include_preset_messages()
{
    PresetMessageFixture fixture;

    const ControlCatalogSnapshot catalog = dispatchControlCatalogSnapshotForTest(fixture.messageBus);
    const ControlCatalogEntry* keysDescriptor = findCatalogEntry(catalog, GetPresetKeysMessage::MessageId);
    const ControlCatalogEntry* getDescriptor = findCatalogEntry(catalog, GetPresetValueMessage::MessageId);
    const ControlCatalogEntry* setDescriptor = findCatalogEntry(catalog, SetPresetValueMessage::MessageId);
    const ControlCatalogEntry* removeDescriptor = findCatalogEntry(catalog, RemovePresetValueMessage::MessageId);

    TEST_ASSERT_EQUAL_UINT32(4, catalog.registrationVersion);
    TEST_ASSERT_EQUAL_UINT32(5, static_cast<uint32_t>(catalog.messages.size()));
    TEST_ASSERT_NOT_NULL(keysDescriptor);
    TEST_ASSERT_NOT_NULL(getDescriptor);
    TEST_ASSERT_NOT_NULL(setDescriptor);
    TEST_ASSERT_NOT_NULL(removeDescriptor);
    TEST_ASSERT_TRUE(keysDescriptor->requestSchema.empty());
    TEST_ASSERT_EQUAL_STRING(PresetKeysSnapshot::JsonSchema.data(), keysDescriptor->responseSchema.c_str());
    TEST_ASSERT_EQUAL_STRING(PresetValueSnapshot::JsonSchema.data(), getDescriptor->responseSchema.c_str());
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
    RUN_TEST(test_preset_phase_f_messages_use_http_like_ids);
    RUN_TEST(test_preset_phase_f_typed_dispatch_returns_keys_and_values);
    RUN_TEST(test_preset_phase_f_json_dispatch_serializes_and_reads_object_values);
    RUN_TEST(test_preset_phase_f_registration_descriptors_include_preset_messages);
    return UNITY_END();
}

int run_test_a2_preset_message_phase_f()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}