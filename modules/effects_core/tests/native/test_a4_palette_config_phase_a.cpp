#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include "modules/effects_core/firmware/CatalogManager.h"
#include "modules/effects_core/firmware/CatalogSpecs.h"

void test_palette_source_roundtrip_supports_inline_stops()
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    const std::string source = lumalink::effects::makeFullRangeStopPaletteSource("000000", "FFFFFF");
    json["paletteSource"] = source.c_str();

    const std::string parsed = json["paletteSource"] | "";
    TEST_ASSERT_EQUAL_STRING(source.c_str(), parsed.c_str());
    const auto parsedStops = lumalink::json::deserialize<std::string, lumalink::effects::PaletteStopsSpec>(
        json["paletteSource"].as<JsonVariantConst>());
    TEST_ASSERT_TRUE(parsedStops.has_value());
}

void test_palette_source_roundtrip_supports_catalog_selection()
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["paletteSource"] = "aurora";

    const std::string parsed = json["paletteSource"] | "";
    TEST_ASSERT_EQUAL_STRING("aurora", parsed.c_str());
    const auto parsedStops = lumalink::json::deserialize<std::string, lumalink::effects::PaletteStopsSpec>(
        json["paletteSource"].as<JsonVariantConst>());
    TEST_ASSERT_FALSE(parsedStops.has_value());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_palette_source_roundtrip_supports_inline_stops);
    RUN_TEST(test_palette_source_roundtrip_supports_catalog_selection);
    return UNITY_END();
}

int run_test_a4_palette_config_phase_a()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}