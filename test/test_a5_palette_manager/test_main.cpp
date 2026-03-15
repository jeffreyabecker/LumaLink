#include <fstream>
#include <vector>

#include <unity.h>

#include "config/PaletteConfig.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "render/PaletteFactory.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::PaletteCatalogConfig;
using PicoLED::PaletteCatalogStore;
using PicoLED::PaletteDefinitionConfig;
using PicoLED::PaletteSourceKind;
using PicoLED::RuntimePaletteHandle;
using PicoLED::Test::HostFsFixture;

namespace
{

static constexpr std::string_view FallbackPaletteId = "fallback";

std::map<std::string, std::string> parseParams(const char* paramsJson)
{
    JsonDocument document;
    const DeserializationError error = deserializeJson(document, paramsJson);
    if (error || !document.is<JsonObjectConst>())
    {
        return {};
    }

    return PicoLED::Detail::readPaletteParamsMap(document.as<JsonObjectConst>());
}

void writeFile(const std::filesystem::path& path, const char* content)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream file(path.string(), std::ios::binary | std::ios::trunc);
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

PaletteDefinitionConfig makeGeneratorPalette(const char* id, const char* displayName, double sortOrder,
                                             const char* generatorId, const char* paramsJson)
{
    PaletteDefinitionConfig palette;
    palette.id = id;
    palette.displayName = displayName;
    palette.sortOrder = sortOrder;
    palette.source.kind = PaletteSourceKind::Generator;
    palette.source.generatorId = generatorId;
    palette.source.params = parseParams(paramsJson);
    palette.source.hasGeneratorField = true;
    palette.source.hasParamsField = true;
    palette.source.hasParamsObject = true;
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
          "hueOffset": 0
        }
      }
    },
    {
      "id": "smooth",
      "displayName": "Smooth",
      "sortOrder": 30.0,
      "source": {
        "generatorId": "lw.random-smooth",
        "params": {
          "stopCount": 4,
          "seed": 1234,
          "progressStep": 12
        }
      }
    },
    {
      "id": "temporal-rainbow",
      "displayName": "Temporal Rainbow",
      "sortOrder": 35.0,
      "source": {
        "generatorId": "lw.temporal-rainbow",
        "params": {
          "stepIndex": 3
        }
      }
    },
    {
      "id": "cycle",
      "displayName": "Cycle",
      "sortOrder": 40.0,
      "source": {
        "generatorId": "lw.random-cycle",
        "params": {
          "stopCount": 4,
          "seed": 5678,
          "cycleStep": 8
        }
      }
    }
  ]
})");
}

void writeMultiChannelStopCatalog(HostFsFixture& fixture)
{
    writeFile(fixture.rootPath() / "config" / "default-palettes.json", R"({
  "$schema": "./default-palettes.schema.json",
  "version": 1,
  "palettes": [
    {
      "id": "rgb",
      "displayName": "RGB",
      "sortOrder": 10.0,
      "source": {
        "stops": "0,112233|255,AABBCC"
      }
    },
    {
      "id": "rgbw",
      "displayName": "RGBW",
      "sortOrder": 20.0,
      "source": {
        "stops": "0,11223344|255,AABBCCDD"
      }
    },
    {
      "id": "rgbcw",
      "displayName": "RGBCW",
      "sortOrder": 30.0,
      "source": {
        "stops": "0,1122334455|255,AABBCCDDEE"
      }
    }
  ]
})");
}

RuntimePaletteHandle buildResolvedPalette(std::span<const PaletteDefinitionConfig> palettes, std::string_view paletteId)
{
    if (palettes.empty())
    {
        return nullptr;
    }

    const PaletteDefinitionConfig* fallback = &palettes.front();
    const PaletteDefinitionConfig* selected = nullptr;

    for (const PaletteDefinitionConfig& palette : palettes)
    {
        if (palette.id == FallbackPaletteId)
        {
            fallback = &palette;
        }

        if (palette.id == paletteId)
        {
            selected = &palette;
        }
    }

    return PicoLED::buildRuntimePaletteFromDefinition(selected == nullptr ? *fallback : *selected);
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
    PaletteCatalogStore paletteManager(configurationManager);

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
    PaletteCatalogStore paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_EQUAL_UINT32(1, paletteManager.palettes().size());
    TEST_ASSERT_EQUAL_STRING("valid", paletteManager.palettes()[0].id.c_str());

    const PaletteCatalogConfig writtenCatalog = configurationManager.read<PaletteCatalogConfig>("palettes");
    TEST_ASSERT_EQUAL_UINT32(1, writtenCatalog.palettes.size());
    TEST_ASSERT_EQUAL_STRING("valid", writtenCatalog.palettes[0].id.c_str());
}

void test_palette_manager_replaces_active_catalog_and_persists_sorted_result()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteCatalogStore paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    PaletteCatalogConfig replacement;
    replacement.version = 2;
    replacement.palettes.push_back(makeStopPalette("twilight", "Twilight", 30.0, "0,220044|255,FF66AA"));
    replacement.palettes.push_back(makeStopPalette("fallback", "Fallback", 10.0, "0,000000|255,FFFFFF"));

    TEST_ASSERT_TRUE(paletteManager.replaceActiveCatalog(replacement));
    TEST_ASSERT_EQUAL_UINT32(2, paletteManager.palettes().size());
    TEST_ASSERT_EQUAL_STRING("fallback", paletteManager.palettes()[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("twilight", paletteManager.palettes()[1].id.c_str());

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
    PaletteCatalogStore paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    RuntimePaletteHandle fallback = buildResolvedPalette(paletteManager.palettes(), "fallback");
    RuntimePaletteHandle resolved = buildResolvedPalette(paletteManager.palettes(), "missing-palette");
    TEST_ASSERT_NOT_NULL(fallback.get());
    TEST_ASSERT_NOT_NULL(resolved.get());

    const auto fallbackStops = fallback->stops();
    const auto resolvedStops = resolved->stops();
    TEST_ASSERT_EQUAL_UINT32(fallbackStops.size(), resolvedStops.size());
    for (std::size_t index = 0; index < fallbackStops.size() && index < resolvedStops.size(); ++index)
    {
        TEST_ASSERT_EQUAL_UINT32(fallbackStops[index].index, resolvedStops[index].index);
        TEST_ASSERT_TRUE(fallbackStops[index].color == resolvedStops[index].color);
    }
}

void test_palette_manager_resolve_palette_returns_independent_runtime_instances()
{
    HostFsFixture fixture;
    writeGeneratorCatalog(fixture);

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteCatalogStore paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    RuntimePaletteHandle first = buildResolvedPalette(paletteManager.palettes(), "cycle");
    RuntimePaletteHandle second = buildResolvedPalette(paletteManager.palettes(), "cycle");
    TEST_ASSERT_NOT_NULL(first.get());
    TEST_ASSERT_NOT_NULL(second.get());
    TEST_ASSERT_TRUE(first.get() != second.get());

    first->update(1);

    const auto firstStops = first->stops();
    const auto secondStops = second->stops();
    bool diverged = false;
    for (std::size_t index = 0; index < firstStops.size() && index < secondStops.size(); ++index)
    {
        if (firstStops[index].index != secondStops[index].index || firstStops[index].color != secondStops[index].color)
        {
            diverged = true;
            break;
        }
    }

    TEST_ASSERT_TRUE(diverged);
}

void test_palette_manager_registers_documented_generator_ids_and_resolves_generator_palettes()
{
    HostFsFixture fixture;
    writeGeneratorCatalog(fixture);

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteCatalogStore paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    RuntimePaletteHandle rainbow = buildResolvedPalette(paletteManager.palettes(), "rainbow");
    RuntimePaletteHandle temporalRainbow = buildResolvedPalette(paletteManager.palettes(), "temporal-rainbow");
    RuntimePaletteHandle smooth = buildResolvedPalette(paletteManager.palettes(), "smooth");
    RuntimePaletteHandle cycle = buildResolvedPalette(paletteManager.palettes(), "cycle");
    TEST_ASSERT_NOT_NULL(rainbow.get());
    TEST_ASSERT_NOT_NULL(temporalRainbow.get());
    TEST_ASSERT_NOT_NULL(smooth.get());
    TEST_ASSERT_NOT_NULL(cycle.get());

    const auto rainbowStops = rainbow->stops();
    TEST_ASSERT_EQUAL_UINT32(4, rainbowStops.size());
    TEST_ASSERT_EQUAL_UINT8(0, rainbowStops[0].index);
    TEST_ASSERT_EQUAL_UINT8(255, rainbowStops[3].index);
    const auto temporalStops = temporalRainbow->stops();
    TEST_ASSERT_EQUAL_UINT32(2, temporalStops.size());
    TEST_ASSERT_EQUAL_UINT8(0, temporalStops[0].index);
    TEST_ASSERT_EQUAL_UINT8(255, temporalStops[1].index);
    TEST_ASSERT_EQUAL_UINT32(4, smooth->stops().size());
    TEST_ASSERT_EQUAL_UINT32(4, cycle->stops().size());
}

void test_palette_manager_refreshes_generator_palettes_without_mutating_static_stops()
{
    HostFsFixture fixture;
    writeGeneratorCatalog(fixture);

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteCatalogStore paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    RuntimePaletteHandle staticPalette = buildResolvedPalette(paletteManager.palettes(), "static-base");
    RuntimePaletteHandle temporalRainbow = buildResolvedPalette(paletteManager.palettes(), "temporal-rainbow");
    RuntimePaletteHandle animatedPalette = buildResolvedPalette(paletteManager.palettes(), "cycle");
    TEST_ASSERT_NOT_NULL(staticPalette.get());
    TEST_ASSERT_NOT_NULL(temporalRainbow.get());
    TEST_ASSERT_NOT_NULL(animatedPalette.get());

    std::vector<PicoLED::Color> staticBefore(8);
    std::vector<PicoLED::Color> staticAfter(8);
    std::vector<PicoLED::Color> temporalBefore(8);
    std::vector<PicoLED::Color> temporalAfter(8);
    std::vector<PicoLED::Color> animatedBefore(8);
    std::vector<PicoLED::Color> animatedAfter(8);

    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(*staticPalette, 0, staticBefore));
    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(*temporalRainbow, 0, temporalBefore));
    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(*animatedPalette, 0, animatedBefore));

    for (uint8_t step = 0; step < 4; ++step)
    {
        temporalRainbow->update(1);
        animatedPalette->update(1);
    }

    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(*staticPalette, 0, staticAfter));
    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(*temporalRainbow, 0, temporalAfter));
    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(*animatedPalette, 0, animatedAfter));

    TEST_ASSERT_TRUE(staticBefore == staticAfter);
    TEST_ASSERT_FALSE(temporalBefore == temporalAfter);
    TEST_ASSERT_FALSE(animatedBefore == animatedAfter);

    ConfigurationManager secondConfigurationManager(fixture.filesystem(), "/config");
    PaletteCatalogStore secondPaletteManager(secondConfigurationManager);

    TEST_ASSERT_TRUE(secondConfigurationManager.begin());
    TEST_ASSERT_TRUE(secondPaletteManager.begin());

    RuntimePaletteHandle replayPalette = buildResolvedPalette(secondPaletteManager.palettes(), "cycle");
    TEST_ASSERT_NOT_NULL(replayPalette.get());
    for (uint8_t step = 0; step < 4; ++step)
    {
        replayPalette->update(1);
    }

    std::vector<PicoLED::Color> animatedReplay(8);
    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(*replayPalette, 0, animatedReplay));
    TEST_ASSERT_TRUE(animatedAfter == animatedReplay);
}

void test_palette_manager_rejects_invalid_or_unsupported_catalog_replacement()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteCatalogStore paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    const std::size_t beforeCount = paletteManager.palettes().size();

    PaletteCatalogConfig unknownGeneratorCatalog;
    unknownGeneratorCatalog.version = 2;
    unknownGeneratorCatalog.palettes.push_back(
        makeGeneratorPalette("unknown", "Unknown", 30.0, "lw.unknown", "{\"stopCount\":4}"));
    TEST_ASSERT_FALSE(paletteManager.replaceActiveCatalog(unknownGeneratorCatalog));

    PaletteCatalogConfig invalidRainbowCatalog;
    invalidRainbowCatalog.version = 2;
    invalidRainbowCatalog.palettes.push_back(
        makeGeneratorPalette("bad-rainbow", "Bad Rainbow", 40.0, "lw.rainbow", "{\"stopCount\":1,\"saturation\":2.0}"));
    TEST_ASSERT_FALSE(paletteManager.replaceActiveCatalog(invalidRainbowCatalog));

    PaletteCatalogConfig invalidTemporalRainbowCatalog;
    invalidTemporalRainbowCatalog.version = 2;
    invalidTemporalRainbowCatalog.palettes.push_back(makeGeneratorPalette(
        "bad-temporal-rainbow", "Bad Temporal Rainbow", 41.0, "lw.temporal-rainbow", "{\"stepIndex\":4294967296}"));
    TEST_ASSERT_FALSE(paletteManager.replaceActiveCatalog(invalidTemporalRainbowCatalog));

    PaletteCatalogConfig legacyRainbowCatalog;
    legacyRainbowCatalog.version = 2;
    legacyRainbowCatalog.palettes.push_back(
        makeGeneratorPalette("legacy-rainbow", "Legacy Rainbow", 42.0, "lw.rainbow", "{\"updateStep\":1}"));
    TEST_ASSERT_FALSE(paletteManager.replaceActiveCatalog(legacyRainbowCatalog));

    PaletteCatalogConfig legacyTemporalRainbowCatalog;
    legacyTemporalRainbowCatalog.version = 2;
    legacyTemporalRainbowCatalog.palettes.push_back(makeGeneratorPalette(
        "legacy-temporal-rainbow", "Legacy Temporal Rainbow", 43.0, "lw.temporal-rainbow", "{\"updateStep\":3}"));
    TEST_ASSERT_FALSE(paletteManager.replaceActiveCatalog(legacyTemporalRainbowCatalog));

    TEST_ASSERT_EQUAL_UINT32(beforeCount, paletteManager.palettes().size());
}

void test_palette_manager_resolves_documented_multichannel_stop_palettes()
{
    HostFsFixture fixture;
    writeMultiChannelStopCatalog(fixture);

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteCatalogStore paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_EQUAL_UINT32(3, paletteManager.palettes().size());

    RuntimePaletteHandle rgb = buildResolvedPalette(paletteManager.palettes(), "rgb");
    RuntimePaletteHandle rgbw = buildResolvedPalette(paletteManager.palettes(), "rgbw");
    RuntimePaletteHandle rgbcw = buildResolvedPalette(paletteManager.palettes(), "rgbcw");
    TEST_ASSERT_NOT_NULL(rgb.get());
    TEST_ASSERT_NOT_NULL(rgbw.get());
    TEST_ASSERT_NOT_NULL(rgbcw.get());
    TEST_ASSERT_EQUAL_UINT32(2, rgb->stops().size());
    TEST_ASSERT_EQUAL_UINT32(2, rgbw->stops().size());
    TEST_ASSERT_EQUAL_UINT32(2, rgbcw->stops().size());
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_palette_manager_seeds_active_catalog_from_defaults_on_first_boot);
    RUN_TEST(test_palette_manager_filters_invalid_active_entries_and_keeps_valid_palettes);
    RUN_TEST(test_palette_manager_replaces_active_catalog_and_persists_sorted_result);
    RUN_TEST(test_palette_manager_resolves_missing_palette_ids_to_fallback_palette);
    RUN_TEST(test_palette_manager_resolve_palette_returns_independent_runtime_instances);
    RUN_TEST(test_palette_manager_registers_documented_generator_ids_and_resolves_generator_palettes);
    RUN_TEST(test_palette_manager_refreshes_generator_palettes_without_mutating_static_stops);
    RUN_TEST(test_palette_manager_rejects_invalid_or_unsupported_catalog_replacement);
    RUN_TEST(test_palette_manager_resolves_documented_multichannel_stop_palettes);
    return UNITY_END();
}