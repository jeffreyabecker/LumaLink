#include "../support/include/ConsolidatedNativeSuite.h"

#include <ArduinoJson.h>

#include <span>
#include <string>
#include <vector>

#include <LumaLinkPlatform.h>
#include <unity.h>

#include "HostFsFixture.h"
#include "BuiltInPaletteModuleSupport.h"
#include "kernel/ConfigurationManager.h"
#include "modules/effects_core/firmware/PaletteCatalogStore.h"
#include "modules/effects_core/firmware/PaletteCatalogStore.h"
#include "TestPaletteFactories.h"

using lumalink::ConfigurationManager;
using lumalink::PaletteCatalogStore;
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

std::string configDocumentPath(const HostFsFixture& fixture, std::string_view relativePath)
{
    std::string path = fixture.configRoot();
    if (!path.empty() && path.back() != '/')
    {
        path.push_back('/');
    }

    path.append(relativePath.begin(), relativePath.end());
    return path;
}

void writeFile(lumalink::platform::filesystem::IFileSystem& filesystem, const std::string_view path,
               const std::string_view content)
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
            const std::size_t endIndex =
                nextSeparator == std::string::npos ? separatorIndex : std::min(nextSeparator, separatorIndex);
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

    lumalink::platform::filesystem::FileHandle file =
        filesystem.open(fullPath, lumalink::platform::filesystem::FileOpenMode::Write);
    TEST_ASSERT_TRUE(file != nullptr);
    const auto* bytes = reinterpret_cast<const uint8_t*>(content.data());
    TEST_ASSERT_EQUAL_UINT32(content.size(), file->write(std::span<const uint8_t>(bytes, content.size())));
    file->flush();
    file->close();
}

void writeFile(lumalink::platform::filesystem::IFileSystem& filesystem, const std::string_view path,
               const std::span<const uint8_t> content)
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
            const std::size_t endIndex =
                nextSeparator == std::string::npos ? separatorIndex : std::min(nextSeparator, separatorIndex);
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

    lumalink::platform::filesystem::FileHandle file =
        filesystem.open(fullPath, lumalink::platform::filesystem::FileOpenMode::Write);
    TEST_ASSERT_TRUE(file != nullptr);
    TEST_ASSERT_EQUAL_UINT32(content.size(), file->write(std::span<const uint8_t>(content.data(), content.size())));
    file->flush();
    file->close();
}

 std::vector<uint8_t> readFile(lumalink::platform::filesystem::IFileSystem& filesystem,
                                            const std::string_view path)
{
    const std::string fullPath(path);
    lumalink::platform::filesystem::FileHandle file =
        filesystem.open(fullPath, lumalink::platform::filesystem::FileOpenMode::Read);
    TEST_ASSERT_TRUE(file != nullptr);
    const std::optional<std::size_t> fileSize = file->size();
    TEST_ASSERT_TRUE(fileSize.has_value());

    std::vector<uint8_t> content(*fileSize);
    if (*fileSize > 0U)
    {
        const std::size_t bytesRead = file->readBytes(content.data(), content.size());
        content.resize(bytesRead);
    }

    file->close();
    return content;
}

 std::vector<uint8_t> makeMsgPackDocument(const JsonDocument& document)
{
    const std::size_t contentSize = measureMsgPack(document);
    std::vector<uint8_t> content(contentSize);
    const std::size_t bytesWritten = serializeMsgPack(document, content.data(), content.size());
    TEST_ASSERT_EQUAL_UINT32(content.size(), bytesWritten);
    return content;
}

 std::vector<uint8_t> makeStoppedPaletteEntryDocument(const std::string_view id,
                                                                   const std::string_view displayName,
                                                                   const std::string_view stops)
{
    JsonDocument document;
    JsonObject root = document.to<JsonObject>();
    root["kind"] = "stopped";
    root["id"] = id;
    root["displayName"] = displayName;
    root["stops"] = stops;
    root["parameters"].to<JsonArray>();
    return makeMsgPackDocument(document);
}

 std::vector<uint8_t> makeHomepagePaletteCurationDocument(std::initializer_list<const char*> paletteIds)
{
    JsonDocument document;
    JsonObject root = document.to<JsonObject>();
    root["schemaVersion"] = 1;
    root["kind"] = "palette-homepage-curation";
    JsonArray ids = root["paletteIds"].to<JsonArray>();
    for (const char* paletteId : paletteIds)
    {
        ids.add(paletteId);
    }

    return makeMsgPackDocument(document);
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
    PaletteCatalogStore paletteManager;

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
    PaletteCatalogStore paletteManager;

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

void test_palette_manager_persists_palette_upserts_and_reloads_library_state()
{
    HostFsFixture fixture;
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());

    TEST_ASSERT_TRUE(configManager.begin());
    PaletteCatalogStore paletteManager(configManager);

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
    TEST_ASSERT_TRUE(paletteManager.upsertPalette("custom-dawn", "Custom Dawn", "0,010203|255,FDFCFB"));

    const std::optional<lumalink::PaletteCatalogEntry> persistedPalette = paletteManager.findPalette("custom-dawn");
    TEST_ASSERT_TRUE(persistedPalette.has_value());
    TEST_ASSERT_TRUE(persistedPalette->kind == lumalink::PaletteKind::Stopped);

    ConfigurationManager reloadedConfigManager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(reloadedConfigManager.begin());
    PaletteCatalogStore reloadedManager(reloadedConfigManager);
    TEST_ASSERT_TRUE(reloadedManager.begin());
    const std::optional<lumalink::PaletteCatalogEntry> record = reloadedManager.findPalette("custom-dawn");
    TEST_ASSERT_TRUE(record.has_value());
    TEST_ASSERT_TRUE(record->kind == lumalink::PaletteKind::Stopped);
    TEST_ASSERT_TRUE(record->stops.has_value());
    TEST_ASSERT_EQUAL_STRING("Custom Dawn", record->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("0,010203|255,FDFCFB", record->stops->c_str());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_palette_manager_resolves_missing_palette_ids_to_fallback_palette);
    RUN_TEST(test_palette_manager_accepts_inline_stop_sources_without_registration);
    RUN_TEST(test_palette_manager_persists_palette_upserts_and_reloads_library_state);
    return UNITY_END();
}

int run_test_a5_palette_manager()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}