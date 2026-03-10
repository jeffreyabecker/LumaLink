#include <fstream>
#include <vector>

#include <unity.h>

#include "config/PaletteConfig.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/PaletteManager.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::PaletteCatalogConfig;
using PicoLED::PaletteDefinitionConfig;
using PicoLED::PaletteManager;
using PicoLED::PaletteSourceKind;
using PicoLED::Test::HostFsFixture;

namespace
{

void writeFile(const std::filesystem::path& path, const char* content)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << content;
}

PaletteDefinitionConfig makeStopPalette(const char* id, const char* displayName, double sortOrder, const char* stops)
{
    PaletteDefinitionConfig palette;
    palette.id = id;
    palette.displayName = displayName;
    palette.sortOrder = sortOrder;
    palette.source.kind = PaletteSourceKind::Stops;
    palette.source.stops = stops;
    palette.source.hasStopsField = true;
    return palette;
}

void writeDefaultCatalog(HostFsFixture& fixture)
{
    writeFile(fixture.rootPath() / "config" / "default-palettes.json", R"({
  "$schema": "./default-palettes.schema.json",
  "version": 1,
  "palettes": [
    {
      "id": "fallback",
      "displayName": "Fallback",
      "sortOrder": 20.0,
      "source": {
        "stops": "0,000000|255,FFFFFF"
      }
    },
    {
      "id": "aurora",
      "displayName": "Aurora",
      "sortOrder": 10.0,
      "source": {
        "stops": "0,000033|255,00FFCC"
      }
    }
  ]
})");
}

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_palette_manager_seeds_active_catalog_from_defaults_on_first_boot()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(paletteManager.ready());
    TEST_ASSERT_EQUAL_UINT32(2, paletteManager.palettes().size());
    TEST_ASSERT_EQUAL_STRING("aurora", paletteManager.palettes()[0].id.c_str());

    const PaletteCatalogConfig writtenCatalog = configurationManager.read<PaletteCatalogConfig>("palettes");
    TEST_ASSERT_EQUAL_UINT32(2, writtenCatalog.palettes.size());
    TEST_ASSERT_EQUAL_STRING("aurora", writtenCatalog.palettes[0].id.c_str());
}

void test_palette_manager_filters_invalid_active_entries_and_keeps_valid_palettes()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    writeFile(fixture.rootPath() / "config" / "palettes.json", R"({
  "$schema": "./palettes.schema.json",
  "version": 1,
  "palettes": [
    {
      "id": "valid",
      "displayName": "Valid",
      "sortOrder": 30.0,
      "source": {
        "stops": "0,110000|255,FFAA00"
      }
    },
    {
      "id": "Bad Id",
      "displayName": "Invalid",
      "sortOrder": 40.0,
      "source": {
        "stops": "0,GGGGGG"
      }
    }
  ]
})");

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_EQUAL_UINT32(1, paletteManager.palettes().size());
    TEST_ASSERT_EQUAL_STRING("valid", paletteManager.palettes()[0].id.c_str());

    const PaletteCatalogConfig writtenCatalog = configurationManager.read<PaletteCatalogConfig>("palettes");
    TEST_ASSERT_EQUAL_UINT32(1, writtenCatalog.palettes.size());
    TEST_ASSERT_EQUAL_STRING("valid", writtenCatalog.palettes[0].id.c_str());
}

void test_palette_manager_supports_update_remove_and_reorder_persistence()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    PaletteDefinitionConfig twilight = makeStopPalette("twilight", "Twilight", 30.0, "0,220044|255,FF66AA");
    TEST_ASSERT_TRUE(paletteManager.upsertPalette(twilight));
    TEST_ASSERT_EQUAL_UINT32(3, paletteManager.palettes().size());

    twilight.displayName = "Twilight Updated";
    twilight.sortOrder = 5.0;
    TEST_ASSERT_TRUE(paletteManager.upsertPalette(twilight));
    TEST_ASSERT_EQUAL_STRING("twilight", paletteManager.palettes()[0].id.c_str());

    std::vector<std::string> order{"fallback", "aurora", "twilight"};
    TEST_ASSERT_TRUE(paletteManager.reorderPalettes(order));
    TEST_ASSERT_EQUAL_STRING("fallback", paletteManager.palettes()[0].id.c_str());

    TEST_ASSERT_TRUE(paletteManager.removePalette("aurora"));
    TEST_ASSERT_EQUAL_UINT32(2, paletteManager.palettes().size());
    TEST_ASSERT_EQUAL_STRING("fallback", paletteManager.palettes()[0].id.c_str());

    const PaletteCatalogConfig writtenCatalog = configurationManager.read<PaletteCatalogConfig>("palettes");
    TEST_ASSERT_EQUAL_UINT32(2, writtenCatalog.palettes.size());
    TEST_ASSERT_EQUAL_STRING("fallback", writtenCatalog.palettes[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("twilight", writtenCatalog.palettes[1].id.c_str());
}

void test_palette_manager_resolves_missing_palette_ids_to_fallback_palette()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    const PicoLED::PaletteDefinitionConfig* fallback = paletteManager.fallbackPalette();
    TEST_ASSERT_NOT_NULL(fallback);
    TEST_ASSERT_EQUAL_STRING("aurora", fallback->id.c_str());

    const PicoLED::PaletteDefinitionConfig& resolved = paletteManager.resolvePalette("missing-palette");
    TEST_ASSERT_EQUAL_STRING("aurora", resolved.id.c_str());
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_palette_manager_seeds_active_catalog_from_defaults_on_first_boot);
    RUN_TEST(test_palette_manager_filters_invalid_active_entries_and_keeps_valid_palettes);
    RUN_TEST(test_palette_manager_supports_update_remove_and_reorder_persistence);
    RUN_TEST(test_palette_manager_resolves_missing_palette_ids_to_fallback_palette);
    return UNITY_END();
}