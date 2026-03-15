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
    json["paletteSource"] = "0,000000|255,FFFFFF";

    TEST_ASSERT_EQUAL_STRING("0,000000|255,FFFFFF", json["paletteSource"] | "");

    const std::string parsed = PicoLED::paletteSourceFromJsonValue(json["paletteSource"]);
    TEST_ASSERT_EQUAL_STRING("0,000000|255,FFFFFF", parsed.c_str());
    TEST_ASSERT_TRUE(PicoLED::paletteSourceLooksLikeStops(parsed));
}

void test_palette_source_roundtrip_supports_catalog_selection()
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["paletteSource"] = "aurora";

    TEST_ASSERT_EQUAL_STRING("aurora", json["paletteSource"] | "");

    const std::string parsed = PicoLED::paletteSourceFromJsonValue(json["paletteSource"]);
    TEST_ASSERT_EQUAL_STRING("aurora", parsed.c_str());
    TEST_ASSERT_FALSE(PicoLED::paletteSourceLooksLikeStops(parsed));
}

void test_palette_source_reads_legacy_object_shapes()
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    JsonObject paletteSource = json["paletteSource"].to<JsonObject>();
    paletteSource["paletteId"] = "aurora";

    const std::string parsed = PicoLED::paletteSourceFromJsonValue(json["paletteSource"]);
    TEST_ASSERT_EQUAL_STRING("aurora", parsed.c_str());
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_palette_source_roundtrip_supports_inline_stops);
    RUN_TEST(test_palette_source_roundtrip_supports_catalog_selection);
    RUN_TEST(test_palette_source_reads_legacy_object_shapes);
    return UNITY_END();
}