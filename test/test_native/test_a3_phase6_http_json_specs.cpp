#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <optional>
#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "modules/http/firmware/HttpCatalogController.h"
#include "modules/http/firmware/HttpSystemController.h"
#include "render/PaletteDefinitions.h"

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
    std::vector<lumalink::render::EffectCatalogEntry> effects;
    effects.push_back({"sparkle", "Sparkle", "effects_core", "Sparkles pixels", "overlay,fun", {}});

    JsonDocument effectsJson = serializeOrFail<lumalink::render::EffectCatalogSpec>(effects);
    const auto decodedEffects =
        deserializeOrFail<std::vector<lumalink::render::EffectCatalogEntry>, lumalink::render::EffectCatalogSpec>(
            effectsJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedEffects == effects);

    std::vector<lumalink::StoppedPaletteRecord> paletteList = {{"sunrise", "Sunrise", "0,000000|255,FFFFFF"}};

    JsonDocument paletteListJson = serializeOrFail<lumalink::StoppedPaletteListSpec>(paletteList);
    const auto decodedPaletteList =
        deserializeOrFail<std::vector<lumalink::StoppedPaletteRecord>, lumalink::StoppedPaletteListSpec>(
            paletteListJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedPaletteList == paletteList);

    std::vector<std::string> homepage = {"lw.rainbow", "sunrise"};

    JsonDocument homepageJson = serializeOrFail<lumalink::HomepagePaletteCurationSpec>(homepage);
    const auto decodedHomepage = deserializeOrFail<std::vector<std::string>, lumalink::HomepagePaletteCurationSpec>(
        homepageJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedHomepage == homepage);
}

void test_system_http_specs_round_trip_request_and_response_shapes()
{
    lumalink::SystemStatus runtime;
    runtime.power = true;
    runtime.brightness = 255;
    runtime.maxBrightness = 255;
    runtime.lifecycleState = "running";
    runtime.ready = true;
    runtime.degraded = false;
    runtime.millisecondsPerTick = 16;
    runtime.degradedReasons = {};

    JsonDocument runtimeJson = serializeOrFail<lumalink::SystemStatusSpec>(runtime);
    const auto decodedRuntime =
        deserializeOrFail<lumalink::SystemStatus, lumalink::SystemStatusSpec>(runtimeJson.as<JsonVariantConst>());
    TEST_ASSERT_EQUAL_STRING("running", decodedRuntime.lifecycleState.c_str());
    TEST_ASSERT_TRUE(decodedRuntime.ready);

    const lumalink::SystemControlMutationResult mutationResult{
        .outcome = lumalink::SystemControlMutationOutcome::Updated,
        .stateVersion = 42,
        .previousStateVersion = 41,
    };

    JsonDocument mutationResultJson = serializeOrFail<lumalink::SystemControlMutationResultSpec>(mutationResult);
    const auto decodedMutationResult =
        deserializeOrFail<lumalink::SystemControlMutationResult, lumalink::SystemControlMutationResultSpec>(
            mutationResultJson.as<JsonVariantConst>());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::SystemControlMutationOutcome::Updated),
                      static_cast<int>(decodedMutationResult.outcome));
    TEST_ASSERT_EQUAL(42, decodedMutationResult.stateVersion);
    TEST_ASSERT_TRUE(decodedMutationResult.previousStateVersion.has_value());
    TEST_ASSERT_EQUAL(41, decodedMutationResult.previousStateVersion.value());

    lumalink::HardwareSnapshot hardware;
    hardware.resourcePools = {{"gpioPin", 30, 5, 25, true}};
    hardware.allocations = {{"gpioPin", 2, "outputInstance", "strip-1", "data"}};

    JsonDocument hardwareJson = serializeOrFail<lumalink::HardwareSnapshotSpec>(hardware);
    const auto decodedHardware = deserializeOrFail<lumalink::HardwareSnapshot, lumalink::HardwareSnapshotSpec>(
        hardwareJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedHardware == hardware);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_catalog_http_specs_round_trip_catalog_and_palette_shapes);
    RUN_TEST(test_system_http_specs_round_trip_request_and_response_shapes);
    return UNITY_END();
}

} // namespace

int run_test_a3_phase6_http_json_specs()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}