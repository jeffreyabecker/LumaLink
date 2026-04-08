#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <optional>
#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "modules/http/firmware/HttpCatalogJsonSpecs.h"
#include "modules/http/firmware/HttpPresetJsonSpecs.h"
#include "modules/http/firmware/HttpSystemJsonSpecs.h"

namespace
{

struct EffectCatalogEntryView
{
    std::string id;
    std::string displayName;
    std::string sourceModule;
    std::string description;
    std::string tags;
    std::vector<lumalink::render::EffectParameterDescriptor> parameters;

    [[nodiscard]] bool operator==(const EffectCatalogEntryView& other) const = default;
};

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
    std::vector<EffectCatalogEntryView> effects;
    effects.push_back({"sparkle", "Sparkle", "effects_core", "Sparkles pixels", "overlay,fun", {}});

    JsonDocument effectsJson = serializeOrFail<lumalink::http_catalog_json::EffectCatalogSpec>(effects);
    const auto decodedEffects =
        deserializeOrFail<std::vector<EffectCatalogEntryView>, lumalink::http_catalog_json::EffectCatalogSpec>(
            effectsJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedEffects == effects);

    std::vector<lumalink::StoppedPaletteRecord> paletteList = {{"sunrise", "Sunrise", "0,000000|255,FFFFFF"}};

    JsonDocument paletteListJson = serializeOrFail<lumalink::http_catalog_json::StoppedPaletteListSpec>(paletteList);
    const auto decodedPaletteList =
        deserializeOrFail<std::vector<lumalink::StoppedPaletteRecord>,
                          lumalink::http_catalog_json::StoppedPaletteListSpec>(paletteListJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedPaletteList == paletteList);

    std::vector<std::string> homepage = {"lw.rainbow", "sunrise"};

    JsonDocument homepageJson = serializeOrFail<lumalink::http_catalog_json::HomepagePaletteCurationSpec>(homepage);
    const auto decodedHomepage =
        deserializeOrFail<std::vector<std::string>, lumalink::http_catalog_json::HomepagePaletteCurationSpec>(
            homepageJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedHomepage == homepage);
}

void test_preset_and_system_http_specs_round_trip_request_and_response_shapes()
{
    std::vector<std::string> keys = {"alpha", "beta"};

    JsonDocument keysJson = serializeOrFail<lumalink::http_preset_json::PresetKeysSpec>(keys);
    const auto decodedKeys = deserializeOrFail<std::vector<std::string>, lumalink::http_preset_json::PresetKeysSpec>(
        keysJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedKeys == keys);

    JsonDocument presetValueInput;
    presetValueInput["key"] = "alpha";
    presetValueInput["value"]["nested"] = true;
    const auto decodedPresetRequest = deserializeOrFail<lumalink::http_preset_json::PresetMutationRequest,
                                                        lumalink::http_preset_json::PresetMutationRequestSpec>(
        presetValueInput.as<JsonVariantConst>());
    TEST_ASSERT_EQUAL_STRING("alpha", decodedPresetRequest.key.c_str());
    TEST_ASSERT_TRUE(decodedPresetRequest.value["nested"] | false);

    lumalink::http_system_json::RuntimeStatusView runtime;
    runtime.lifecycleState = "running";
    runtime.ready = true;
    runtime.degraded = false;
    runtime.millisecondsPerTick = 16;
    runtime.degradedReasons = {};

    JsonDocument runtimeJson = serializeOrFail<lumalink::http_system_json::RuntimeStatusResponseSpec>(runtime);
    const auto decodedRuntime =
        deserializeOrFail<lumalink::http_system_json::RuntimeStatusView,
                          lumalink::http_system_json::RuntimeStatusResponseSpec>(runtimeJson.as<JsonVariantConst>());
    TEST_ASSERT_EQUAL_STRING("running", decodedRuntime.lifecycleState.c_str());
    TEST_ASSERT_TRUE(decodedRuntime.ready);

    lumalink::http_system_json::HardwareSnapshot hardware;
    hardware.resourcePools = {{lumalink::HardwareResourceType::GpioPin, 30, 5, 25, true}};
    hardware.allocations = {
        {lumalink::HardwareResourceType::GpioPin, 2, lumalink::HardwareOwner::OutputInstance, "strip-1", "data"}};

    JsonDocument hardwareJson = serializeOrFail<lumalink::http_system_json::HardwareSnapshotSpec>(hardware);
    const auto decodedHardware =
        deserializeOrFail<lumalink::http_system_json::HardwareSnapshot,
                          lumalink::http_system_json::HardwareSnapshotSpec>(hardwareJson.as<JsonVariantConst>());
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