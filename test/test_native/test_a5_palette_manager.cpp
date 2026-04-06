#include "../support/include/ConsolidatedNativeSuite.h"

#include <string>
#include <vector>

#include <unity.h>

#include "HostFsFixture.h"
#include "kernel/PaletteCatalogStore.h"
#include "platform/HttpServerAdvancedCompat.h"
#include "render/PaletteDefinitions.h"
#include "TestPaletteFactories.h"

using PicoLED::PaletteCatalogStore;
using PicoLED::RuntimePaletteHandle;
using PicoLED::Test::HostFsFixture;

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

void writeFile(PicoLED::IFileSystem& filesystem, const std::string_view path, const std::string_view content)
{
    const std::string fullPath(path);
    const std::string::size_type separatorIndex = fullPath.find_last_of("/\\");
    if (separatorIndex != std::string::npos)
    {
        std::string currentPath;
        std::size_t index = fullPath.front() == '/' ? 1 : 0;
        if (fullPath.front() == '/')
        {
            currentPath = "/";
        }

        while (index < separatorIndex)
        {
            const std::size_t nextSeparator = fullPath.find('/', index);
            const std::size_t endIndex = nextSeparator == std::string::npos ? separatorIndex : std::min(nextSeparator, separatorIndex);
            const std::string_view segment(fullPath.data() + index, endIndex - index);
            if (!segment.empty())
            {
                if (!currentPath.empty() && currentPath.back() != '/')
                {
                    currentPath.push_back('/');
                }

                currentPath.append(segment.begin(), segment.end());
                if (!filesystem.exists(currentPath.c_str()))
                {
                    TEST_ASSERT_TRUE(filesystem.mkdir(currentPath.c_str()));
                }
            }

            if (nextSeparator == std::string::npos || nextSeparator >= separatorIndex)
            {
                break;
            }

            index = nextSeparator + 1;
        }
    }

    PicoLED::FileHandle file = filesystem.open(fullPath, PicoLED::FileOpenMode::Write);
    TEST_ASSERT_TRUE(file != nullptr);
    const auto* bytes = reinterpret_cast<const uint8_t*>(content.data());
    TEST_ASSERT_EQUAL_UINT32(content.size(), file->write(HttpServerAdvanced::span<const uint8_t>(bytes, content.size())));
    file->flush();
    file->close();
}

} // namespace

static void localSetUp()
{
}

static void localTearDown()
{
}

void test_palette_manager_seeds_compiled_core_catalog_on_begin()
{
    PaletteCatalogStore paletteManager;

    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(paletteManager.ready());
    TEST_ASSERT_EQUAL_UINT32(4, paletteManager.palettes().size());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", paletteManager.palettes()[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("Rainbow", paletteManager.palettes()[0].displayName.c_str());
}

void test_palette_manager_registers_palette_and_keeps_sorted_result_in_memory()
{
    PaletteCatalogStore paletteManager;

    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(paletteManager.registerPalette(
        "twilight", "Twilight", {},
        PicoLED::Test::makeStopPaletteFactory(PicoLED::Test::makeFullRangeStopPaletteSource("220044", "FF66AA"))));

    TEST_ASSERT_EQUAL_UINT32(5, paletteManager.palettes().size());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", paletteManager.palettes()[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("lw.random-cycle", paletteManager.palettes()[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("twilight", paletteManager.palettes()[4].id.c_str());
}

void test_palette_manager_resolves_missing_palette_ids_to_fallback_palette()
{
    PaletteCatalogStore paletteManager;

    TEST_ASSERT_TRUE(paletteManager.begin());

    RuntimePaletteHandle fallback = paletteManager.createPalette(
        makeStopsSource(PicoLED::Test::makeFullRangeStopPaletteSource("000000", "FFFFFF")));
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

void test_palette_manager_create_palette_returns_independent_runtime_instances()
{
    PaletteCatalogStore paletteManager;

    TEST_ASSERT_TRUE(paletteManager.begin());
    RuntimePaletteHandle first = paletteManager.createPalette(makeCatalogSource("lw.random-cycle"));
    RuntimePaletteHandle second = paletteManager.createPalette(makeCatalogSource("lw.random-cycle"));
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

void test_palette_manager_handles_registered_static_and_animated_palettes()
{
    PaletteCatalogStore paletteManager;

    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(paletteManager.registerPalette(
        "static-base", "Static Base", {},
        PicoLED::Test::makeStopPaletteFactory(PicoLED::Test::makeFullRangeStopPaletteSource("000000", "FFFFFF"))));

    RuntimePaletteHandle staticPalette = paletteManager.createPalette(makeCatalogSource("static-base"));
    RuntimePaletteHandle smoothPalette = paletteManager.createPalette(makeCatalogSource("lw.random-smooth"));
    RuntimePaletteHandle animatedPalette = paletteManager.createPalette(makeCatalogSource("lw.random-cycle"));
    TEST_ASSERT_NOT_NULL(staticPalette.get());
    TEST_ASSERT_NOT_NULL(smoothPalette.get());
    TEST_ASSERT_NOT_NULL(animatedPalette.get());

    std::vector<PicoLED::Color> staticBefore(8);
    std::vector<PicoLED::Color> staticAfter(8);
    std::vector<PicoLED::Color> smoothBefore(8);
    std::vector<PicoLED::Color> smoothAfter(8);
    std::vector<PicoLED::Color> animatedBefore(8);
    std::vector<PicoLED::Color> animatedAfter(8);

    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(*staticPalette, 0, staticBefore));
    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(*smoothPalette, 0, smoothBefore));
    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(*animatedPalette, 0, animatedBefore));

    for (uint8_t step = 0; step < 4; ++step)
    {
        smoothPalette->update(1);
        animatedPalette->update(1);
    }

    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(*staticPalette, 0, staticAfter));
    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(*smoothPalette, 0, smoothAfter));
    TEST_ASSERT_EQUAL_UINT32(8, lw::colors::palettes::samplePalette(*animatedPalette, 0, animatedAfter));

    TEST_ASSERT_TRUE(staticBefore == staticAfter);
    TEST_ASSERT_FALSE(smoothBefore == smoothAfter);
    TEST_ASSERT_FALSE(animatedBefore == animatedAfter);
}

void test_palette_manager_rejects_invalid_palette_registration()
{
    PaletteCatalogStore paletteManager;

    TEST_ASSERT_TRUE(paletteManager.begin());

    const std::size_t beforeCount = paletteManager.palettes().size();

    TEST_ASSERT_FALSE(paletteManager.registerPalette(
        "", "Missing Id", {},
        PicoLED::Test::makeStopPaletteFactory(PicoLED::Test::makeFullRangeStopPaletteSource("000000", "FFFFFF"))));
    TEST_ASSERT_FALSE(paletteManager.registerPalette(
        "Bad Id", "Bad Id", {},
        PicoLED::Test::makeStopPaletteFactory(PicoLED::Test::makeFullRangeStopPaletteSource("000000", "FFFFFF"))));
    TEST_ASSERT_FALSE(paletteManager.registerPalette("valid-id", "", {}, PicoLED::RuntimePaletteFactory{}));
    TEST_ASSERT_FALSE(paletteManager.registerPalette(
        "lw.rainbow", "Duplicate Rainbow", {},
        PicoLED::Test::makeStopPaletteFactory(PicoLED::Test::makeFullRangeStopPaletteSource("111111", "EEEEEE"))));

    TEST_ASSERT_EQUAL_UINT32(beforeCount, paletteManager.palettes().size());
}

void test_palette_manager_accepts_inline_stop_sources_without_registration()
{
    PaletteCatalogStore paletteManager;

    TEST_ASSERT_TRUE(paletteManager.begin());

    RuntimePaletteHandle rgb = paletteManager.createPalette(
        makeStopsSource(PicoLED::Test::makeFullRangeStopPaletteSource("112233", "AABBCC")));
    RuntimePaletteHandle rgbw = paletteManager.createPalette(
        makeStopsSource(PicoLED::Test::makeFullRangeStopPaletteSource("11223344", "AABBCCDD")));
    RuntimePaletteHandle rgbcw = paletteManager.createPalette(
        makeStopsSource(PicoLED::Test::makeFullRangeStopPaletteSource("1122334455", "AABBCCDDEE")));
    TEST_ASSERT_NOT_NULL(rgb.get());
    TEST_ASSERT_NOT_NULL(rgbw.get());
    TEST_ASSERT_NOT_NULL(rgbcw.get());
    TEST_ASSERT_EQUAL_UINT32(2, rgb->stops().size());
    TEST_ASSERT_EQUAL_UINT32(2, rgbw->stops().size());
    TEST_ASSERT_EQUAL_UINT32(2, rgbcw->stops().size());
}

void test_palette_manager_loads_persisted_stopped_palette_records_on_begin()
{
    HostFsFixture fixture;
    writeFile(fixture.filesystem(), "preset-store/palettes/stops/custom-sunrise",
              R"json({"schemaVersion":1,"kind":"stopped-palette","id":"custom-sunrise","displayName":"Custom Sunrise","stops":"0,112233|255,AABBCC"})json");
    writeFile(fixture.filesystem(), "preset-store/palettes/curation/homepage",
              R"json({"schemaVersion":1,"kind":"palette-homepage-curation","paletteIds":["custom-sunrise","lw.rainbow","missing"]})json");

    PaletteCatalogStore paletteManager(fixture.filesystem());

    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_EQUAL_UINT32(5, paletteManager.palettes().size());
    TEST_ASSERT_NOT_NULL(paletteManager.findPalette("custom-sunrise"));
    TEST_ASSERT_NOT_NULL(paletteManager.findStoppedPalette("custom-sunrise"));
    TEST_ASSERT_EQUAL_UINT32(2, paletteManager.homepagePaletteIds().size());
    TEST_ASSERT_EQUAL_STRING("custom-sunrise", paletteManager.homepagePaletteIds()[0].c_str());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", paletteManager.homepagePaletteIds()[1].c_str());

    RuntimePaletteHandle runtimePalette = paletteManager.createPalette("custom-sunrise");
    TEST_ASSERT_NOT_NULL(runtimePalette.get());
    TEST_ASSERT_EQUAL_UINT32(2, runtimePalette->stops().size());
}

void test_palette_manager_persists_stopped_palette_upserts_and_reloads_library_state()
{
    HostFsFixture fixture;
    PaletteCatalogStore paletteManager(fixture.filesystem());

    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_EQUAL_UINT32(1, paletteManager.catalogVersion());
    TEST_ASSERT_EQUAL_UINT32(1, paletteManager.libraryVersion());
    TEST_ASSERT_TRUE(paletteManager.upsertStoppedPalette("custom-dawn", "Custom Dawn", "0,010203|255,FDFCFB"));
    TEST_ASSERT_EQUAL_UINT32(2, paletteManager.catalogVersion());
    TEST_ASSERT_EQUAL_UINT32(2, paletteManager.libraryVersion());
    TEST_ASSERT_NOT_NULL(paletteManager.findStoppedPalette("custom-dawn"));

    PaletteCatalogStore reloadedManager(fixture.filesystem());
    TEST_ASSERT_TRUE(reloadedManager.begin());
    const auto* record = reloadedManager.findStoppedPalette("custom-dawn");
    TEST_ASSERT_NOT_NULL(record);
    TEST_ASSERT_EQUAL_STRING("Custom Dawn", record->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("0,010203|255,FDFCFB", record->stops.c_str());
}

void test_palette_manager_persists_homepage_curation_updates_across_reload()
{
    HostFsFixture fixture;
    PaletteCatalogStore paletteManager(fixture.filesystem());

    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(paletteManager.upsertStoppedPalette("custom-dawn", "Custom Dawn", "0,010203|255,FDFCFB"));
    TEST_ASSERT_TRUE(paletteManager.setHomepagePaletteIds({"lw.rainbow", "custom-dawn", "lw.rainbow", "missing"}));
    TEST_ASSERT_EQUAL_UINT32(2, paletteManager.homepagePaletteIds().size());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", paletteManager.homepagePaletteIds()[0].c_str());
    TEST_ASSERT_EQUAL_STRING("custom-dawn", paletteManager.homepagePaletteIds()[1].c_str());

    PaletteCatalogStore reloadedManager(fixture.filesystem());
    TEST_ASSERT_TRUE(reloadedManager.begin());
    TEST_ASSERT_EQUAL_UINT32(2, reloadedManager.homepagePaletteIds().size());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", reloadedManager.homepagePaletteIds()[0].c_str());
    TEST_ASSERT_EQUAL_STRING("custom-dawn", reloadedManager.homepagePaletteIds()[1].c_str());
}

void test_palette_manager_persists_reordered_homepage_curation_through_set_and_get()
{
    HostFsFixture fixture;
    PaletteCatalogStore paletteManager(fixture.filesystem());

    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(paletteManager.upsertStoppedPalette("custom-dawn", "Custom Dawn", "0,010203|255,FDFCFB"));
    TEST_ASSERT_TRUE(paletteManager.upsertStoppedPalette("custom-dusk", "Custom Dusk", "0,220044|255,FF66AA"));
    TEST_ASSERT_TRUE(paletteManager.setHomepagePaletteIds({"custom-dawn", "lw.rainbow", "custom-dusk"}));
    TEST_ASSERT_TRUE(paletteManager.setHomepagePaletteIds({"custom-dusk", "custom-dawn", "lw.rainbow"}));

    TEST_ASSERT_EQUAL_UINT32(3, paletteManager.homepagePaletteIds().size());
    TEST_ASSERT_EQUAL_STRING("custom-dusk", paletteManager.homepagePaletteIds()[0].c_str());
    TEST_ASSERT_EQUAL_STRING("custom-dawn", paletteManager.homepagePaletteIds()[1].c_str());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", paletteManager.homepagePaletteIds()[2].c_str());

    PaletteCatalogStore reloadedManager(fixture.filesystem());
    TEST_ASSERT_TRUE(reloadedManager.begin());
    TEST_ASSERT_EQUAL_UINT32(3, reloadedManager.homepagePaletteIds().size());
    TEST_ASSERT_EQUAL_STRING("custom-dusk", reloadedManager.homepagePaletteIds()[0].c_str());
    TEST_ASSERT_EQUAL_STRING("custom-dawn", reloadedManager.homepagePaletteIds()[1].c_str());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", reloadedManager.homepagePaletteIds()[2].c_str());
}

void test_palette_manager_remove_prunes_homepage_curation_and_persists_result()
{
    HostFsFixture fixture;
    PaletteCatalogStore paletteManager(fixture.filesystem());

    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(paletteManager.upsertStoppedPalette("custom-dusk", "Custom Dusk", "0,220044|255,FF66AA"));
    TEST_ASSERT_TRUE(paletteManager.setHomepagePaletteIds({"custom-dusk", "lw.rainbow", "custom-dusk", "missing"}));
    TEST_ASSERT_EQUAL_UINT32(2, paletteManager.homepagePaletteIds().size());
    TEST_ASSERT_TRUE(paletteManager.removeStoppedPalette("custom-dusk"));
    TEST_ASSERT_NULL(paletteManager.findStoppedPalette("custom-dusk"));
    TEST_ASSERT_EQUAL_UINT32(1, paletteManager.homepagePaletteIds().size());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", paletteManager.homepagePaletteIds()[0].c_str());

    PaletteCatalogStore reloadedManager(fixture.filesystem());
    TEST_ASSERT_TRUE(reloadedManager.begin());
    TEST_ASSERT_NULL(reloadedManager.findStoppedPalette("custom-dusk"));
    TEST_ASSERT_EQUAL_UINT32(1, reloadedManager.homepagePaletteIds().size());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", reloadedManager.homepagePaletteIds()[0].c_str());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_palette_manager_seeds_compiled_core_catalog_on_begin);
    RUN_TEST(test_palette_manager_registers_palette_and_keeps_sorted_result_in_memory);
    RUN_TEST(test_palette_manager_resolves_missing_palette_ids_to_fallback_palette);
    RUN_TEST(test_palette_manager_create_palette_returns_independent_runtime_instances);
    RUN_TEST(test_palette_manager_handles_registered_static_and_animated_palettes);
    RUN_TEST(test_palette_manager_rejects_invalid_palette_registration);
    RUN_TEST(test_palette_manager_accepts_inline_stop_sources_without_registration);
    RUN_TEST(test_palette_manager_loads_persisted_stopped_palette_records_on_begin);
    RUN_TEST(test_palette_manager_persists_stopped_palette_upserts_and_reloads_library_state);
    RUN_TEST(test_palette_manager_persists_homepage_curation_updates_across_reload);
    RUN_TEST(test_palette_manager_persists_reordered_homepage_curation_through_set_and_get);
    RUN_TEST(test_palette_manager_remove_prunes_homepage_curation_and_persists_result);
    return UNITY_END();
}

int run_test_a5_palette_manager()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}