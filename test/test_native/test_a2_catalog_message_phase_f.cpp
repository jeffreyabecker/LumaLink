#include "../support/include/ConsolidatedNativeSuite.h"

#include <algorithm>
#include <memory>
#include <string>

#include <unity.h>

#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "msgbus/MessageBus.h"
#include "msgbus/effects/EffectCatalogMessageRegistration.h"
#include "msgbus/effects/EffectCatalogMessages.h"
#include "msgbus/palettes/PaletteCatalogMessageRegistration.h"
#include "msgbus/palettes/PaletteCatalogMessages.h"

using PicoLED::ConfigurationManager;
using PicoLED::EffectManager;
using PicoLED::PaletteCatalogStore;
using PicoLED::MsgBus::MessageBus;
using PicoLED::MsgBus::Control::ControlCatalogEntry;
using PicoLED::MsgBus::Control::ControlCatalogSnapshot;
using PicoLED::MsgBus::Control::GetControlCatalogMessage;
using PicoLED::MsgBus::Effects::EffectCatalogSnapshot;
using PicoLED::MsgBus::Effects::GetEffectCatalogMessage;
using PicoLED::MsgBus::Palettes::GetPaletteCatalogMessage;
using PicoLED::MsgBus::Palettes::PaletteCatalogSnapshot;
using PicoLED::Render::BaseEffectPtr;
using PicoLED::Render::EffectParameterControlType;
using PicoLED::Render::EffectParameterDescriptor;
using PicoLED::Render::EffectParameterValueType;
using PicoLED::Render::EffectRegistration;
using PicoLED::Test::HostFsFixture;

namespace
{

[[nodiscard]] EffectParameterDescriptor makeBrightnessParameter()
{
    EffectParameterDescriptor descriptor;
    descriptor.id = "brightness";
    descriptor.displayName = "Brightness";
    descriptor.valueType = EffectParameterValueType::Integer;
    descriptor.controlType = EffectParameterControlType::Slider;
    descriptor.initialValue = int32_t{128};
    descriptor.minValue = int32_t{0};
    descriptor.maxValue = int32_t{255};
    return descriptor;
}

[[nodiscard]] EffectRegistration makeEffectRegistration()
{
    EffectRegistration registration;
    registration.id = "effects.test.wave";
    registration.displayName = "Test Wave";
    registration.sourceModule = "effects.test";
    registration.description = "Test effect for msgbus catalog queries";
    registration.tags = "test,wave";
    registration.parameters.push_back(makeBrightnessParameter());
    registration.factory = []() -> BaseEffectPtr { return {}; };
    return registration;
}

class EffectCatalogMessageFixture
{
  public:
    EffectCatalogMessageFixture()
        : configurationManager(filesystemFixture.filesystem(), filesystemFixture.configRoot().c_str())
    {
        TEST_ASSERT_TRUE(configurationManager.begin());
        TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration()));
        TEST_ASSERT_TRUE(PicoLED::MsgBus::Effects::registerEffectCatalogMessages(messageBus, effectManager));
    }

    HostFsFixture filesystemFixture{};
    ConfigurationManager configurationManager;
    EffectManager effectManager;
    MessageBus messageBus;
};

class PaletteCatalogMessageFixture
{
  public:
    PaletteCatalogMessageFixture()
    {
        TEST_ASSERT_TRUE(paletteStore.begin());
        TEST_ASSERT_TRUE(PicoLED::MsgBus::Palettes::registerPaletteCatalogMessages(messageBus, paletteStore));
    }

    PaletteCatalogStore paletteStore;
    MessageBus messageBus;
};

ControlCatalogSnapshot dispatchControlCatalogSnapshotForTest(const MessageBus& bus)
{
    const auto result = bus.dispatch(GetControlCatalogMessage{}, "test");
    TEST_ASSERT_TRUE(result.has_value());
    return result.value();
}

const ControlCatalogEntry* findCatalogEntry(const ControlCatalogSnapshot& snapshot, const std::string_view messageId)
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

void test_effect_phase_f_message_uses_http_like_id()
{
    TEST_ASSERT_EQUAL_STRING("effects.catalog.get", std::string(GetEffectCatalogMessage::MessageId).c_str());
}

void test_effect_phase_f_typed_dispatch_returns_effect_catalog_snapshot()
{
    EffectCatalogMessageFixture fixture;

    const auto result = fixture.messageBus.dispatch(GetEffectCatalogMessage{}, "http", 111, 4321);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result->schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(fixture.effectManager.registrations().size()), result->stateVersion);
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(fixture.effectManager.registrations().size()),
                             result->catalogVersion);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(result->effects.size()));
    TEST_ASSERT_EQUAL_STRING("effects.test.wave", result->effects[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("Brightness", result->effects[0].parameters[0].displayName.c_str());
}

void test_effect_phase_f_json_dispatch_routes_effect_catalog_message()
{
    EffectCatalogMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = GetEffectCatalogMessage::MessageId.data();
    request["correlationId"] = 112;

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_STRING(GetEffectCatalogMessage::MessageId.data(), response["messageId"] | "");
    TEST_ASSERT_EQUAL_UINT32(112, response["correlationId"] | 0);

    const JsonObjectConst payload = response["payload"].as<JsonObjectConst>();
    const JsonArrayConst effects = payload["effects"].as<JsonArrayConst>();
    const JsonObjectConst effect = effects[0].as<JsonObjectConst>();
    const JsonArrayConst parameters = effect["parameters"].as<JsonArrayConst>();
    const JsonObjectConst parameter = parameters[0].as<JsonObjectConst>();

    TEST_ASSERT_EQUAL_UINT32(1, payload["schemaVersion"] | 0);
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(fixture.effectManager.registrations().size()),
                             payload["stateVersion"] | 0);
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(fixture.effectManager.registrations().size()),
                             payload["catalogVersion"] | 0);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(effects.size()));
    TEST_ASSERT_EQUAL_STRING("effects.test.wave", effect["id"] | "");
    TEST_ASSERT_EQUAL_STRING("test,wave", effect["tags"] | "");
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(parameters.size()));
    TEST_ASSERT_EQUAL_STRING("brightness", parameter["id"] | "");
}

void test_effect_phase_f_registration_descriptors_include_effect_catalog_message()
{
    EffectCatalogMessageFixture fixture;

    const ControlCatalogSnapshot catalog = dispatchControlCatalogSnapshotForTest(fixture.messageBus);
    const ControlCatalogEntry* effectDescriptor = findCatalogEntry(catalog, GetEffectCatalogMessage::MessageId);

    TEST_ASSERT_EQUAL_UINT32(1, catalog.registrationVersion);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(catalog.messages.size()));
    TEST_ASSERT_EQUAL_STRING("control.catalog.get", catalog.messages[0].messageId.c_str());
    TEST_ASSERT_NOT_NULL(effectDescriptor);
    TEST_ASSERT_EQUAL_STRING("effects.catalog.get", effectDescriptor->messageId.c_str());
    TEST_ASSERT_TRUE(effectDescriptor->requestSchema.empty());
    TEST_ASSERT_EQUAL_STRING(EffectCatalogSnapshot::JsonSchema.data(), effectDescriptor->responseSchema.c_str());
}

void test_palette_phase_f_message_uses_http_like_id()
{
    TEST_ASSERT_EQUAL_STRING("palettes.catalog.get", std::string(GetPaletteCatalogMessage::MessageId).c_str());
}

void test_palette_phase_f_typed_dispatch_returns_palette_catalog_snapshot()
{
    PaletteCatalogMessageFixture fixture;

    const auto result = fixture.messageBus.dispatch(GetPaletteCatalogMessage{}, "http", 121, 5678);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result->schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(fixture.paletteStore.catalogVersion()), result->stateVersion);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(result->palettes.size()));

    const auto rainbowIterator = std::find_if(result->palettes.begin(), result->palettes.end(),
                                              [](const auto& palette) { return palette.id == "lw.rainbow"; });
    TEST_ASSERT_TRUE(rainbowIterator != result->palettes.end());
    TEST_ASSERT_EQUAL_STRING("Rainbow", rainbowIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(rainbowIterator->parameters.size()));
}

void test_palette_phase_f_json_dispatch_routes_palette_catalog_message()
{
    PaletteCatalogMessageFixture fixture;
    JsonDocument requestDocument;
    JsonObject request = requestDocument.to<JsonObject>();
    request["messageId"] = GetPaletteCatalogMessage::MessageId.data();
    request["correlationId"] = 122;

    const JsonDocument responseDocument =
        fixture.messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), "serial");
    const JsonObjectConst response = responseDocument.as<JsonObjectConst>();

    TEST_ASSERT_TRUE(response["ok"] | false);
    TEST_ASSERT_EQUAL_STRING(GetPaletteCatalogMessage::MessageId.data(), response["messageId"] | "");
    TEST_ASSERT_EQUAL_UINT32(122, response["correlationId"] | 0);

    const JsonObjectConst payload = response["payload"].as<JsonObjectConst>();
    const JsonArrayConst palettes = payload["palettes"].as<JsonArrayConst>();

    TEST_ASSERT_EQUAL_UINT32(1, payload["schemaVersion"] | 0);
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(fixture.paletteStore.catalogVersion()), payload["stateVersion"] | 0);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(palettes.size()));

    bool foundRainbow = false;
    for (JsonVariantConst paletteValue : palettes)
    {
        const JsonObjectConst palette = paletteValue.as<JsonObjectConst>();
        if (std::string_view(palette["id"] | "") != "lw.rainbow")
        {
            continue;
        }

        foundRainbow = true;
        TEST_ASSERT_EQUAL_STRING("Rainbow", palette["displayName"] | "");
        TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(palette["parameters"].as<JsonArrayConst>().size()));
        break;
    }

    TEST_ASSERT_TRUE(foundRainbow);
}

void test_palette_phase_f_registration_descriptors_include_palette_catalog_message()
{
    PaletteCatalogMessageFixture fixture;

    const ControlCatalogSnapshot catalog = dispatchControlCatalogSnapshotForTest(fixture.messageBus);
    const ControlCatalogEntry* paletteDescriptor = findCatalogEntry(catalog, GetPaletteCatalogMessage::MessageId);

    TEST_ASSERT_EQUAL_UINT32(1, catalog.registrationVersion);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(catalog.messages.size()));
    TEST_ASSERT_EQUAL_STRING("control.catalog.get", catalog.messages[0].messageId.c_str());
    TEST_ASSERT_NOT_NULL(paletteDescriptor);
    TEST_ASSERT_EQUAL_STRING("palettes.catalog.get", paletteDescriptor->messageId.c_str());
    TEST_ASSERT_TRUE(paletteDescriptor->requestSchema.empty());
    TEST_ASSERT_EQUAL_STRING(PaletteCatalogSnapshot::JsonSchema.data(), paletteDescriptor->responseSchema.c_str());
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
    RUN_TEST(test_effect_phase_f_message_uses_http_like_id);
    RUN_TEST(test_effect_phase_f_typed_dispatch_returns_effect_catalog_snapshot);
    RUN_TEST(test_effect_phase_f_json_dispatch_routes_effect_catalog_message);
    RUN_TEST(test_effect_phase_f_registration_descriptors_include_effect_catalog_message);
    RUN_TEST(test_palette_phase_f_message_uses_http_like_id);
    RUN_TEST(test_palette_phase_f_typed_dispatch_returns_palette_catalog_snapshot);
    RUN_TEST(test_palette_phase_f_json_dispatch_routes_palette_catalog_message);
    RUN_TEST(test_palette_phase_f_registration_descriptors_include_palette_catalog_message);
    return UNITY_END();
}

int run_test_a2_catalog_message_phase_f()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}