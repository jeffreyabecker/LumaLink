#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include "render/PaletteDefinitions.h"

void setUp()
{
}

void tearDown()
{
}

void test_palette_source_roundtrip_supports_inline_stops()
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    const std::string source = PicoLED::makeFullRangeStopPaletteSource("000000", "FFFFFF");
    json["paletteSource"] = source.c_str();

    const std::string parsed = json["paletteSource"] | "";
    TEST_ASSERT_EQUAL_STRING(source.c_str(), parsed.c_str());
    TEST_ASSERT_TRUE(PicoLED::paletteSourceLooksLikeStops(parsed));
}

void test_palette_source_roundtrip_supports_catalog_selection()
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["paletteSource"] = "aurora";

    const std::string parsed = json["paletteSource"] | "";
    TEST_ASSERT_EQUAL_STRING("aurora", parsed.c_str());
    TEST_ASSERT_FALSE(PicoLED::paletteSourceLooksLikeStops(parsed));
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
    return PicoLED::Test::runConsolidatedSuite(setUp, tearDown, runUnitySuite);
}