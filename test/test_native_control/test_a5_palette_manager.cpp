#include "../support/include/ConsolidatedNativeSuite.h"

#include <vector>

#include <unity.h>

#include "kernel/PaletteCatalogStore.h"
#include "render/PaletteDefinitions.h"
#include "TestPaletteFactories.h"

using PicoLED::PaletteCatalogStore;
using PicoLED::RuntimePaletteHandle;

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
    return UNITY_END();
}

int run_test_a5_palette_manager()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}