#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <optional>
#include <string>
#include <vector>

#include <json.h>

#include "modules/http/firmware/HttpCatalogJsonSpecs.h"
#include "modules/http/firmware/HttpPresetJsonSpecs.h"
#include "modules/http/firmware/HttpSystemJsonSpecs.h"

namespace
{

template <typename Target, typename Spec> Target deserializeOrFail(const JsonVariantConst source)
{
    const auto decoded = lumalink::json::deserialize<Target, Spec>(source);
    TEST_ASSERT_TRUE(decoded.has_value());
    return *decoded;
}

template <typename Spec, typename Source> JsonDocument serializeOrFail(const Source& value)
{
    JsonDocument document;
    const auto result = lumalink::json::serialize<Spec>(value, document);
    TEST_ASSERT_TRUE(result.has_value());
    return document;
}

static void localSetUp()
{
}

static void localTearDown()
{
}

void test_catalog_http_specs_round_trip_catalog_and_palette_shapes()
{
    lumalink::http_catalog_json::EffectCatalogResponse effects;
    effects.schemaVersion = 1;
    effects.stateVersion = 4;
    effects.catalogVersion = 4;
    effects.effects.push_back({"sparkle", "Sparkle", "effects_core", "Sparkles pixels", "overlay,fun", {}});

    JsonDocument effectsJson = serializeOrFail<lumalink::http_catalog_json::EffectCatalogResponseSpec>(effects);
    const auto decodedEffects =
        deserializeOrFail<lumalink::http_catalog_json::EffectCatalogResponse,
                          lumalink::http_catalog_json::EffectCatalogResponseSpec>(effectsJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedEffects == effects);

    lumalink::http_catalog_json::StoppedPaletteListResponse paletteList;
    paletteList.schemaVersion = 1;
    paletteList.stateVersion = 3;
    paletteList.palettes = {{"sunrise", "Sunrise", "0,000000|255,FFFFFF"}};

    JsonDocument paletteListJson =
        serializeOrFail<lumalink::http_catalog_json::StoppedPaletteListResponseSpec>(paletteList);
    const auto decodedPaletteList = deserializeOrFail<lumalink::http_catalog_json::StoppedPaletteListResponse,
                                                      lumalink::http_catalog_json::StoppedPaletteListResponseSpec>(
        paletteListJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedPaletteList == paletteList);

    lumalink::http_catalog_json::HomepagePaletteCurationResponse homepage;
    homepage.schemaVersion = 1;
    homepage.stateVersion = 9;
    homepage.paletteIds = {"lw.rainbow", "sunrise"};

    JsonDocument homepageJson =
        serializeOrFail<lumalink::http_catalog_json::HomepagePaletteCurationResponseSpec>(homepage);
    const auto decodedHomepage = deserializeOrFail<lumalink::http_catalog_json::HomepagePaletteCurationResponse,
                                                   lumalink::http_catalog_json::HomepagePaletteCurationResponseSpec>(
        homepageJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedHomepage == homepage);
}

void test_preset_and_system_http_specs_round_trip_request_and_response_shapes()
{
    lumalink::http_preset_json::PresetKeysResponse keys;
    keys.schemaVersion = 1;
    keys.stateVersion = 8;
    keys.keys = {"alpha", "beta"};

    JsonDocument keysJson = serializeOrFail<lumalink::http_preset_json::PresetKeysResponseSpec>(keys);
    const auto decodedKeys =
        deserializeOrFail<lumalink::http_preset_json::PresetKeysResponse,
                          lumalink::http_preset_json::PresetKeysResponseSpec>(keysJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedKeys == keys);

    JsonDocument presetValueInput;
    presetValueInput["key"] = "alpha";
    presetValueInput["value"]["nested"] = true;
    const auto decodedPresetRequest = deserializeOrFail<lumalink::http_preset_json::PresetMutationRequest,
                                                        lumalink::http_preset_json::PresetMutationRequestSpec>(
        presetValueInput.as<JsonVariantConst>());
    TEST_ASSERT_EQUAL_STRING("alpha", decodedPresetRequest.key.c_str());
    TEST_ASSERT_TRUE(decodedPresetRequest.value["nested"] | false);

    lumalink::RuntimeControlSnapshot runtime;
    runtime.schemaVersion = 2;
    runtime.stateVersion = 12;
    runtime.lifecycleState = "running";
    runtime.ready = true;
    runtime.degraded = false;
    runtime.millisecondsPerTick = 16;
    runtime.degradedReasons = {};

    JsonDocument runtimeJson = serializeOrFail<lumalink::http_system_json::RuntimeStatusResponseSpec>(runtime);
    const auto decodedRuntime =
        deserializeOrFail<lumalink::RuntimeControlSnapshot, lumalink::http_system_json::RuntimeStatusResponseSpec>(
            runtimeJson.as<JsonVariantConst>());
    TEST_ASSERT_EQUAL_STRING("running", decodedRuntime.lifecycleState.c_str());
    TEST_ASSERT_TRUE(decodedRuntime.ready);

    lumalink::http_system_json::HardwareSnapshotResponse hardware;
    hardware.schemaVersion = 1;
    hardware.stateVersion = 2;
    hardware.resourcePools = {{"gpioPin", 30, 5, 25, true}};
    hardware.allocations = {{"gpioPin", 2, "outputInstance", "strip-1", "data"}};

    JsonDocument hardwareJson = serializeOrFail<lumalink::http_system_json::HardwareSnapshotResponseSpec>(hardware);
    const auto decodedHardware = deserializeOrFail<lumalink::http_system_json::HardwareSnapshotResponse,
                                                   lumalink::http_system_json::HardwareSnapshotResponseSpec>(
        hardwareJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedHardware == hardware);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_catalog_http_specs_round_trip_catalog_and_palette_shapes);
    RUN_TEST(test_preset_and_system_http_specs_round_trip_request_and_response_shapes);
    return UNITY_END();
}

} // namespace

int run_test_a3_phase6_http_json_specs()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}