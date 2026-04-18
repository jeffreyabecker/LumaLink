#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include "HostFsFixture.h"
#include "BuiltInPaletteModuleSupport.h"
#include "ConfigurationManager.h"
#include "modules/effects_core/firmware/CatalogManager.h"
#include "modules/effects_core/firmware/CatalogManager.h"
#include "TestPaletteFactories.h"

using lumalink::ConfigurationManager;
using lumalink::RuntimePaletteHandle;
using lumalink::test::HostFsFixture;

namespace
{
std::string makeCatalogSource(std::string_view paletteId)
{
    return std::string(paletteId);
}

std::string makeStopsSource(std::string_view stops)
{
    return std::string(stops);
}

} // namespace

static void localSetUp()
{
}

static void localTearDown()
{
}

void test_palette_manager_resolves_missing_palette_ids_to_fallback_palette()
{
    HostFsFixture fixture;
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());
    lumalink::effects::CatalogManager paletteManager(configManager);

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));

    RuntimePaletteHandle fallback = paletteManager.createPalette(
        makeStopsSource(lumalink::test::makeFullRangeStopPaletteSource("000000", "FFFFFF")));
    RuntimePaletteHandle resolved = paletteManager.createPalette(makeCatalogSource("missing-palette"));
    TEST_ASSERT_NOT_NULL(fallback.get());
    TEST_ASSERT_NOT_NULL(resolved.get());

    const auto fallbackStops = fallback->stops();
    const auto resolvedStops = resolved->stops();
    TEST_ASSERT_EQUAL_UINT32(fallbackStops.size(), resolvedStops.size());
    for (std::size_t index = 0; index < fallbackStops.size(); ++index)
    {
        TEST_ASSERT_EQUAL_UINT32(fallbackStops[index].index, resolvedStops[index].index);
        TEST_ASSERT_TRUE(fallbackStops[index].color == resolvedStops[index].color);
    }
}

void test_palette_manager_accepts_inline_stop_sources_without_registration()
{
    HostFsFixture fixture;
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());
    lumalink::effects::CatalogManager paletteManager(configManager);

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));

    RuntimePaletteHandle rgb = paletteManager.createPalette(
        makeStopsSource(lumalink::test::makeFullRangeStopPaletteSource("112233", "AABBCC")));
    RuntimePaletteHandle rgbw = paletteManager.createPalette(
        makeStopsSource(lumalink::test::makeFullRangeStopPaletteSource("11223344", "AABBCCDD")));
    RuntimePaletteHandle rgbcw = paletteManager.createPalette(
        makeStopsSource(lumalink::test::makeFullRangeStopPaletteSource("1122334455", "AABBCCDDEE")));
    TEST_ASSERT_NOT_NULL(rgb.get());
    TEST_ASSERT_NOT_NULL(rgbw.get());
    TEST_ASSERT_NOT_NULL(rgbcw.get());
    TEST_ASSERT_EQUAL_UINT32(2, rgb->stops().size());
    TEST_ASSERT_EQUAL_UINT32(2, rgbw->stops().size());
    TEST_ASSERT_EQUAL_UINT32(2, rgbcw->stops().size());
}

void test_palette_manager_exposes_schema_documents_for_builtin_and_stopped_palettes()
{
    HostFsFixture fixture;
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());
    lumalink::effects::CatalogManager paletteManager(configManager);

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
    TEST_ASSERT_TRUE(paletteManager.registerPalette("test.generator", "Generator Test",
                                                    lumalink::effects::makeEmptyEffectParameterSchema(),
                                                    lumalink::test::makeRainbowPaletteFactory()));
    TEST_ASSERT_TRUE(paletteManager.upsertPalette("custom-dawn", "Custom Dawn", "0,010203|255,FDFCFB"));

    const std::optional<lumalink::effects::PaletteRegistration> generatorPalette =
        paletteManager.findPalette("test.generator");
    TEST_ASSERT_TRUE(generatorPalette.has_value());
    TEST_ASSERT_TRUE(generatorPalette->parameters.as<JsonVariantConst>().is<JsonObjectConst>());
    TEST_ASSERT_EQUAL_STRING("object", generatorPalette->parameters.as<JsonObjectConst>()["type"] | "");
    TEST_ASSERT_FALSE(generatorPalette->parameters.as<JsonObjectConst>()["additionalProperties"] | true);

    const std::optional<lumalink::effects::PaletteRegistration> stoppedPalette =
        paletteManager.findPalette("custom-dawn");
    TEST_ASSERT_TRUE(stoppedPalette.has_value());
    TEST_ASSERT_TRUE(stoppedPalette->parameters.as<JsonVariantConst>().is<JsonObjectConst>());
    TEST_ASSERT_EQUAL_STRING("object", stoppedPalette->parameters.as<JsonObjectConst>()["type"] | "");
    TEST_ASSERT_FALSE(stoppedPalette->parameters.as<JsonObjectConst>()["additionalProperties"] | true);
}

void test_palette_manager_persists_palette_upserts_and_reloads_library_state()
{
    HostFsFixture fixture;
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());
    lumalink::effects::CatalogManager paletteManager(configManager);

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
    TEST_ASSERT_TRUE(paletteManager.upsertPalette("custom-dawn", "Custom Dawn", "0,010203|255,FDFCFB"));

    const std::optional<lumalink::effects::PaletteRegistration> persistedPalette =
        paletteManager.findPalette("custom-dawn");
    TEST_ASSERT_TRUE(persistedPalette.has_value());
    TEST_ASSERT_TRUE(persistedPalette->kind == lumalink::effects::PaletteKind::Stopped);

    ConfigurationManager reloadedConfigManager(fixture.filesystem(), fixture.configRoot().c_str());
    lumalink::effects::CatalogManager reloadedManager(reloadedConfigManager);
    const std::optional<lumalink::effects::PaletteRegistration> record = reloadedManager.findPalette("custom-dawn");
    TEST_ASSERT_TRUE(record.has_value());
    TEST_ASSERT_TRUE(record->kind == lumalink::effects::PaletteKind::Stopped);
    TEST_ASSERT_TRUE(record->stops.has_value());
    TEST_ASSERT_EQUAL_STRING("Custom Dawn", record->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("0,010203|255,FDFCFB", record->stops->c_str());
}

void test_palette_manager_rejects_invalid_stopped_palette_contracts()
{
    HostFsFixture fixture;
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());
    lumalink::effects::CatalogManager paletteManager(configManager);

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
    TEST_ASSERT_FALSE(paletteManager.upsertPalette("Homepage Palette", "Homepage", "0,010203|255,FDFCFB"));
    TEST_ASSERT_FALSE(paletteManager.upsertPalette("custom-dawn", "", "0,010203|255,FDFCFB"));
    TEST_ASSERT_FALSE(paletteManager.upsertPalette("custom-dawn", "Custom Dawn", "not-stops"));
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_palette_manager_resolves_missing_palette_ids_to_fallback_palette);
    RUN_TEST(test_palette_manager_accepts_inline_stop_sources_without_registration);
    RUN_TEST(test_palette_manager_exposes_schema_documents_for_builtin_and_stopped_palettes);
    RUN_TEST(test_palette_manager_persists_palette_upserts_and_reloads_library_state);
    RUN_TEST(test_palette_manager_rejects_invalid_stopped_palette_contracts);
    return UNITY_END();
}

int run_test_a5_palette_manager()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}