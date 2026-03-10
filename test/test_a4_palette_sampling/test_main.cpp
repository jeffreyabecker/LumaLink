#include <array>
#include <fstream>
#include <vector>

#include <unity.h>

#include "kernel/ConfigurationManager.h"
#include "kernel/PaletteManager.h"
#include "config/PaletteConfig.h"
#include "render/PaletteSampling.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::PaletteDefinitionConfig;
using PicoLED::PaletteManager;
using PicoLED::PaletteRuntimeColor;
using PicoLED::PaletteSourceKind;
using PicoLED::ResolvedPalette;
using PicoLED::Render::PaletteBinding;
using PicoLED::Render::sampleBoundPalette;
using PicoLED::Render::samplePaletteById;
using PicoLED::Render::sampleResolvedPalette;
using PicoLED::Test::HostFsFixture;

namespace
{

void writeFile(const std::filesystem::path& path, const char* content)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << content;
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

void writeGeneratorCatalog(HostFsFixture& fixture)
{
    writeFile(fixture.rootPath() / "config" / "default-palettes.json", R"({
  "$schema": "./default-palettes.schema.json",
  "version": 1,
  "palettes": [
    {
      "id": "static-base",
      "displayName": "Static Base",
      "sortOrder": 10.0,
      "source": {
        "stops": "0,000000|255,FFFFFF"
      }
    },
    {
      "id": "rainbow",
      "displayName": "Rainbow",
      "sortOrder": 20.0,
      "source": {
        "generatorId": "lw.rainbow",
        "params": {
          "stopCount": 4,
          "saturation": 1.0,
          "brightness": 1.0,
          "hueOffset": 0,
          "updateStep": 1
        }
      }
    }
  ]
})");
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

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_palette_sampling_samples_static_palette_by_id()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    const ResolvedPalette& aurora = paletteManager.resolveResolvedPalette("aurora");
    std::array<std::size_t, 2> indexes{aurora.stops.front().position, aurora.stops.back().position};
    std::array<PaletteRuntimeColor, 2> byIdOutput{};
    std::array<PaletteRuntimeColor, 2> directOutput{};

    TEST_ASSERT_EQUAL_UINT32(2, samplePaletteById(paletteManager, "aurora", indexes, byIdOutput));
    TEST_ASSERT_EQUAL_UINT32(2, sampleResolvedPalette(aurora, indexes, directOutput));
    TEST_ASSERT_TRUE(byIdOutput == directOutput);
    TEST_ASSERT_FALSE(byIdOutput[0] == byIdOutput[1]);
}

void test_palette_sampling_missing_palette_id_uses_resolved_fallback()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    const ResolvedPalette& fallback = paletteManager.resolveResolvedPalette("missing-palette");
    std::array<std::size_t, 2> indexes{fallback.stops.front().position, fallback.stops.back().position};
    std::array<PaletteRuntimeColor, 2> directOutput{};
    std::array<PaletteRuntimeColor, 2> fallbackOutput{};

    TEST_ASSERT_EQUAL_UINT32(2, samplePaletteById(paletteManager, "missing-palette", indexes, directOutput));
    TEST_ASSERT_EQUAL_UINT32(2, sampleResolvedPalette(fallback, indexes, fallbackOutput));
    TEST_ASSERT_TRUE(directOutput == fallbackOutput);
}

void test_palette_sampling_uses_generator_backed_resolved_palette_after_refresh()
{
    HostFsFixture fixture;
    writeGeneratorCatalog(fixture);

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    std::array<std::size_t, 4> indexes{0u, 85u, 170u, 255u};
    std::array<PaletteRuntimeColor, 4> before{};
    std::array<PaletteRuntimeColor, 4> after{};

    TEST_ASSERT_EQUAL_UINT32(4, samplePaletteById(paletteManager, "rainbow", indexes, before));
    TEST_ASSERT_TRUE(paletteManager.refreshGeneratedPalettes());
    TEST_ASSERT_EQUAL_UINT32(4, samplePaletteById(paletteManager, "rainbow", indexes, after));
    TEST_ASSERT_FALSE(before == after);
}

void test_palette_binding_rebinds_selected_palette_after_palette_edit()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    PaletteBinding binding("aurora");
    std::array<std::size_t, 2> indexes{0u, 255u};
    std::array<PaletteRuntimeColor, 2> before{};
    std::array<PaletteRuntimeColor, 2> after{};

    TEST_ASSERT_FALSE(binding.usingFallback());
    TEST_ASSERT_EQUAL_UINT32(2, sampleBoundPalette(binding, paletteManager, indexes, before));
    TEST_ASSERT_EQUAL_STRING("aurora", std::string(binding.resolvedPaletteId()).c_str());
    const uint64_t versionBefore = binding.lastResolvedPaletteVersion();

    const PaletteDefinitionConfig updatedAurora =
        makeStopPalette("aurora", "Aurora Updated", 10.0, "0,FF0000|255,00FF00");
    TEST_ASSERT_TRUE(paletteManager.upsertPalette(updatedAurora));

    TEST_ASSERT_EQUAL_UINT32(2, sampleBoundPalette(binding, paletteManager, indexes, after));
    TEST_ASSERT_EQUAL_STRING("aurora", std::string(binding.resolvedPaletteId()).c_str());
    TEST_ASSERT_FALSE(binding.usingFallback());
    TEST_ASSERT_TRUE(binding.lastResolvedPaletteVersion() > versionBefore);
    TEST_ASSERT_FALSE(before == after);
}

void test_palette_binding_rebinds_removed_palette_to_fallback()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    PaletteBinding binding("aurora");
    std::array<std::size_t, 2> indexes{0u, 255u};
    std::array<PaletteRuntimeColor, 2> reboundOutput{};
    std::array<PaletteRuntimeColor, 2> fallbackOutput{};

    TEST_ASSERT_EQUAL_UINT32(2, sampleBoundPalette(binding, paletteManager, indexes, reboundOutput));
    TEST_ASSERT_TRUE(paletteManager.removePalette("aurora"));

    const ResolvedPalette& fallback = paletteManager.resolveResolvedPalette("aurora");

    TEST_ASSERT_EQUAL_UINT32(2, sampleBoundPalette(binding, paletteManager, indexes, reboundOutput));
    TEST_ASSERT_EQUAL_UINT32(2, sampleResolvedPalette(fallback, indexes, fallbackOutput));
    TEST_ASSERT_EQUAL_STRING("fallback", std::string(binding.resolvedPaletteId()).c_str());
    TEST_ASSERT_TRUE(binding.usingFallback());
    TEST_ASSERT_TRUE(reboundOutput == fallbackOutput);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_palette_sampling_samples_static_palette_by_id);
    RUN_TEST(test_palette_sampling_missing_palette_id_uses_resolved_fallback);
    RUN_TEST(test_palette_sampling_uses_generator_backed_resolved_palette_after_refresh);
    RUN_TEST(test_palette_binding_rebinds_selected_palette_after_palette_edit);
    RUN_TEST(test_palette_binding_rebinds_removed_palette_to_fallback);
    return UNITY_END();
}