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
#include "kernel/PaletteCatalogStore.h"
#include "kernel/PaletteCatalogStore.h"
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
    TEST_ASSERT_EQUAL_UINT32(content.size(), file->write(lumalink::span<const uint8_t>(bytes, content.size())));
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
    TEST_ASSERT_EQUAL_UINT32(content.size(),
                             file->write(lumalink::span<const uint8_t>(content.data(), content.size())));
    file->flush();
    file->close();
}

[[nodiscard]] std::vector<uint8_t> readFile(lumalink::platform::filesystem::IFileSystem& filesystem,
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

[[nodiscard]] std::vector<uint8_t> makeMsgPackDocument(const JsonDocument& document)
{
    const std::size_t contentSize = measureMsgPack(document);
    std::vector<uint8_t> content(contentSize);
    const std::size_t bytesWritten = serializeMsgPack(document, content.data(), content.size());
    TEST_ASSERT_EQUAL_UINT32(content.size(), bytesWritten);
    return content;
}

[[nodiscard]] std::vector<uint8_t> makeStoppedPaletteEntryDocument(const std::string_view id,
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

[[nodiscard]] std::vector<uint8_t> makeHomepagePaletteCurationDocument(std::initializer_list<const char*> paletteIds)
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

void test_palette_manager_seeds_compiled_core_catalog_on_begin()
{
    PaletteCatalogStore paletteManager;

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
    TEST_ASSERT_TRUE(paletteManager.ready());
    TEST_ASSERT_EQUAL_UINT32(4, paletteManager.palettes().size());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", paletteManager.palettes()[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("Rainbow", paletteManager.palettes()[0].displayName.c_str());
}

void test_palette_manager_registers_palette_and_keeps_sorted_result_in_memory()
{
    PaletteCatalogStore paletteManager;

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
    TEST_ASSERT_TRUE(paletteManager.registerPalette(
        "twilight", "Twilight", {},
        lumalink::test::makeStopPaletteFactory(lumalink::test::makeFullRangeStopPaletteSource("220044", "FF66AA"))));

    TEST_ASSERT_EQUAL_UINT32(5, paletteManager.palettes().size());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", paletteManager.palettes()[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("lw.random-cycle", paletteManager.palettes()[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("twilight", paletteManager.palettes()[4].id.c_str());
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

void test_palette_manager_create_palette_returns_independent_runtime_instances()
{
    PaletteCatalogStore paletteManager;

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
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

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
    TEST_ASSERT_TRUE(paletteManager.registerPalette(
        "static-base", "Static Base", {},
        lumalink::test::makeStopPaletteFactory(lumalink::test::makeFullRangeStopPaletteSource("000000", "FFFFFF"))));

    RuntimePaletteHandle staticPalette = paletteManager.createPalette(makeCatalogSource("static-base"));
    RuntimePaletteHandle smoothPalette = paletteManager.createPalette(makeCatalogSource("lw.random-smooth"));
    RuntimePaletteHandle animatedPalette = paletteManager.createPalette(makeCatalogSource("lw.random-cycle"));
    TEST_ASSERT_NOT_NULL(staticPalette.get());
    TEST_ASSERT_NOT_NULL(smoothPalette.get());
    TEST_ASSERT_NOT_NULL(animatedPalette.get());

    std::vector<lw::Color> staticBefore(8);
    std::vector<lw::Color> staticAfter(8);
    std::vector<lw::Color> smoothBefore(8);
    std::vector<lw::Color> smoothAfter(8);
    std::vector<lw::Color> animatedBefore(8);
    std::vector<lw::Color> animatedAfter(8);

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

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));

    const std::size_t beforeCount = paletteManager.palettes().size();

    TEST_ASSERT_FALSE(paletteManager.registerPalette(
        "", "Missing Id", {},
        lumalink::test::makeStopPaletteFactory(lumalink::test::makeFullRangeStopPaletteSource("000000", "FFFFFF"))));
    TEST_ASSERT_FALSE(paletteManager.registerPalette(
        "Bad Id", "Bad Id", {},
        lumalink::test::makeStopPaletteFactory(lumalink::test::makeFullRangeStopPaletteSource("000000", "FFFFFF"))));
    TEST_ASSERT_FALSE(paletteManager.registerPalette("valid-id", "", {}, lumalink::RuntimePaletteFactory{}));
    TEST_ASSERT_FALSE(paletteManager.registerPalette(
        "lw.rainbow", "Duplicate Rainbow", {},
        lumalink::test::makeStopPaletteFactory(lumalink::test::makeFullRangeStopPaletteSource("111111", "EEEEEE"))));

    TEST_ASSERT_EQUAL_UINT32(beforeCount, paletteManager.palettes().size());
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

void test_palette_manager_loads_persisted_stopped_palette_records_on_begin()
{
    HostFsFixture fixture;
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());
    const std::vector<uint8_t> sunriseDocument =
        makeStoppedPaletteEntryDocument("custom-sunrise", "Custom Sunrise", "0,112233|255,AABBCC");
    const std::vector<uint8_t> homepageDocument =
        makeHomepagePaletteCurationDocument({"custom-sunrise", "lw.rainbow", "missing"});
    writeFile(fixture.filesystem(), configDocumentPath(fixture, "palettes/custom-sunrise"),
              std::span<const uint8_t>(sunriseDocument.data(), sunriseDocument.size()));
    writeFile(fixture.filesystem(), configDocumentPath(fixture, "palettes/homepage"),
              std::span<const uint8_t>(homepageDocument.data(), homepageDocument.size()));

    TEST_ASSERT_TRUE(configManager.begin());
    PaletteCatalogStore paletteManager(configManager);

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
    TEST_ASSERT_EQUAL_UINT32(5, paletteManager.palettes().size());
    TEST_ASSERT_NOT_NULL(paletteManager.findPalette("custom-sunrise"));
    TEST_ASSERT_TRUE(paletteManager.findStoppedPalette("custom-sunrise").has_value());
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
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());

    TEST_ASSERT_TRUE(configManager.begin());
    PaletteCatalogStore paletteManager(configManager);

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
    TEST_ASSERT_TRUE(paletteManager.upsertStoppedPalette("custom-dawn", "Custom Dawn", "0,010203|255,FDFCFB"));
    TEST_ASSERT_TRUE(paletteManager.findStoppedPalette("custom-dawn").has_value());

    ConfigurationManager reloadedConfigManager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(reloadedConfigManager.begin());
    PaletteCatalogStore reloadedManager(reloadedConfigManager);
    TEST_ASSERT_TRUE(reloadedManager.begin());
    const auto record = reloadedManager.findStoppedPalette("custom-dawn");
    TEST_ASSERT_TRUE(record.has_value());
    TEST_ASSERT_TRUE(record->stops.has_value());
    TEST_ASSERT_EQUAL_STRING("Custom Dawn", record->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("0,010203|255,FDFCFB", record->stops->c_str());
}

void test_palette_manager_writes_msgpack_documents_for_palette_library_state()
{
    HostFsFixture fixture;
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());

    TEST_ASSERT_TRUE(configManager.begin());
    PaletteCatalogStore paletteManager(configManager);

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
    TEST_ASSERT_TRUE(paletteManager.upsertStoppedPalette("custom-dawn", "Custom Dawn", "0,010203|255,FDFCFB"));
    TEST_ASSERT_TRUE(paletteManager.setHomepagePaletteIds({"lw.rainbow", "custom-dawn"}));

    const std::vector<uint8_t> paletteDocument =
        readFile(fixture.filesystem(), configDocumentPath(fixture, "palettes/custom-dawn"));
    const std::vector<uint8_t> homepageDocument =
        readFile(fixture.filesystem(), configDocumentPath(fixture, "palettes/homepage"));

    JsonDocument paletteJson;
    TEST_ASSERT_FALSE(deserializeJson(paletteJson, paletteDocument.data(), paletteDocument.size()) ==
                      DeserializationError::Ok);
    TEST_ASSERT_TRUE(deserializeMsgPack(paletteJson, paletteDocument.data(), paletteDocument.size()) ==
                     DeserializationError::Ok);
    TEST_ASSERT_EQUAL_STRING("stopped", paletteJson["kind"] | "");
    TEST_ASSERT_EQUAL_STRING("custom-dawn", paletteJson["id"] | "");

    JsonDocument homepageJson;
    TEST_ASSERT_FALSE(deserializeJson(homepageJson, homepageDocument.data(), homepageDocument.size()) ==
                      DeserializationError::Ok);
    TEST_ASSERT_TRUE(deserializeMsgPack(homepageJson, homepageDocument.data(), homepageDocument.size()) ==
                     DeserializationError::Ok);
    TEST_ASSERT_EQUAL_STRING("palette-homepage-curation", homepageJson["kind"] | "");
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", homepageJson["paletteIds"][0] | "");
    TEST_ASSERT_EQUAL_STRING("custom-dawn", homepageJson["paletteIds"][1] | "");
}

void test_palette_manager_ignores_json_documents_and_loads_msgpack_documents_on_begin()
{
    HostFsFixture fixture;
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());
    const std::vector<uint8_t> msgPackPaletteBytes =
        makeStoppedPaletteEntryDocument("custom-dusk", "Custom Dusk", "0,220044|255,FF66AA");
    const std::vector<uint8_t> msgPackHomepageBytes =
        makeHomepagePaletteCurationDocument({"custom-dusk", "lw.rainbow"});

    writeFile(
        fixture.filesystem(), configDocumentPath(fixture, "palettes/custom-sunrise"),
        R"json({"kind":"stopped","id":"custom-sunrise","displayName":"Custom Sunrise","stops":"0,112233|255,AABBCC","parameters":[]})json");
    writeFile(fixture.filesystem(), configDocumentPath(fixture, "palettes/custom-dusk"),
              std::span<const uint8_t>(msgPackPaletteBytes.data(), msgPackPaletteBytes.size()));
    writeFile(fixture.filesystem(), configDocumentPath(fixture, "palettes/homepage"),
              std::span<const uint8_t>(msgPackHomepageBytes.data(), msgPackHomepageBytes.size()));

    TEST_ASSERT_TRUE(configManager.begin());
    PaletteCatalogStore paletteManager(configManager);

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
    TEST_ASSERT_FALSE(paletteManager.findStoppedPalette("custom-sunrise").has_value());
    TEST_ASSERT_TRUE(paletteManager.findStoppedPalette("custom-dusk").has_value());
    TEST_ASSERT_EQUAL_UINT32(2, paletteManager.homepagePaletteIds().size());
    TEST_ASSERT_EQUAL_STRING("custom-dusk", paletteManager.homepagePaletteIds()[0].c_str());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", paletteManager.homepagePaletteIds()[1].c_str());
}

void test_palette_manager_persists_homepage_curation_updates_across_reload()
{
    HostFsFixture fixture;
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());

    TEST_ASSERT_TRUE(configManager.begin());
    PaletteCatalogStore paletteManager(configManager);

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
    TEST_ASSERT_TRUE(paletteManager.upsertStoppedPalette("custom-dawn", "Custom Dawn", "0,010203|255,FDFCFB"));
    TEST_ASSERT_TRUE(paletteManager.setHomepagePaletteIds({"lw.rainbow", "custom-dawn", "lw.rainbow", "missing"}));
    TEST_ASSERT_EQUAL_UINT32(2, paletteManager.homepagePaletteIds().size());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", paletteManager.homepagePaletteIds()[0].c_str());
    TEST_ASSERT_EQUAL_STRING("custom-dawn", paletteManager.homepagePaletteIds()[1].c_str());

    ConfigurationManager reloadedConfigManager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(reloadedConfigManager.begin());
    PaletteCatalogStore reloadedManager(reloadedConfigManager);
    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(reloadedManager));
    TEST_ASSERT_EQUAL_UINT32(2, reloadedManager.homepagePaletteIds().size());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", reloadedManager.homepagePaletteIds()[0].c_str());
    TEST_ASSERT_EQUAL_STRING("custom-dawn", reloadedManager.homepagePaletteIds()[1].c_str());
}

void test_palette_manager_persists_reordered_homepage_curation_through_set_and_get()
{
    HostFsFixture fixture;
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());

    TEST_ASSERT_TRUE(configManager.begin());
    PaletteCatalogStore paletteManager(configManager);

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
    TEST_ASSERT_TRUE(paletteManager.upsertStoppedPalette("custom-dawn", "Custom Dawn", "0,010203|255,FDFCFB"));
    TEST_ASSERT_TRUE(paletteManager.upsertStoppedPalette("custom-dusk", "Custom Dusk", "0,220044|255,FF66AA"));
    TEST_ASSERT_TRUE(paletteManager.setHomepagePaletteIds({"custom-dawn", "lw.rainbow", "custom-dusk"}));
    TEST_ASSERT_TRUE(paletteManager.setHomepagePaletteIds({"custom-dusk", "custom-dawn", "lw.rainbow"}));

    TEST_ASSERT_EQUAL_UINT32(3, paletteManager.homepagePaletteIds().size());
    TEST_ASSERT_EQUAL_STRING("custom-dusk", paletteManager.homepagePaletteIds()[0].c_str());
    TEST_ASSERT_EQUAL_STRING("custom-dawn", paletteManager.homepagePaletteIds()[1].c_str());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", paletteManager.homepagePaletteIds()[2].c_str());

    ConfigurationManager reloadedConfigManager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(reloadedConfigManager.begin());
    PaletteCatalogStore reloadedManager(reloadedConfigManager);
    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(reloadedManager));
    TEST_ASSERT_EQUAL_UINT32(3, reloadedManager.homepagePaletteIds().size());
    TEST_ASSERT_EQUAL_STRING("custom-dusk", reloadedManager.homepagePaletteIds()[0].c_str());
    TEST_ASSERT_EQUAL_STRING("custom-dawn", reloadedManager.homepagePaletteIds()[1].c_str());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", reloadedManager.homepagePaletteIds()[2].c_str());
}

void test_palette_manager_remove_prunes_homepage_curation_and_persists_result()
{
    HostFsFixture fixture;
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());

    TEST_ASSERT_TRUE(configManager.begin());
    PaletteCatalogStore paletteManager(configManager);

    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
    TEST_ASSERT_TRUE(paletteManager.upsertStoppedPalette("custom-dusk", "Custom Dusk", "0,220044|255,FF66AA"));
    TEST_ASSERT_TRUE(paletteManager.setHomepagePaletteIds({"custom-dusk", "lw.rainbow", "custom-dusk", "missing"}));
    TEST_ASSERT_EQUAL_UINT32(2, paletteManager.homepagePaletteIds().size());
    TEST_ASSERT_TRUE(paletteManager.removeStoppedPalette("custom-dusk"));
    TEST_ASSERT_FALSE(paletteManager.findStoppedPalette("custom-dusk").has_value());
    TEST_ASSERT_EQUAL_UINT32(1, paletteManager.homepagePaletteIds().size());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", paletteManager.homepagePaletteIds()[0].c_str());

    ConfigurationManager reloadedConfigManager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(reloadedConfigManager.begin());
    PaletteCatalogStore reloadedManager(reloadedConfigManager);
    TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(reloadedManager));
    TEST_ASSERT_FALSE(reloadedManager.findStoppedPalette("custom-dusk").has_value());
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
    RUN_TEST(test_palette_manager_writes_msgpack_documents_for_palette_library_state);
    RUN_TEST(test_palette_manager_ignores_json_documents_and_loads_msgpack_documents_on_begin);
    RUN_TEST(test_palette_manager_persists_homepage_curation_updates_across_reload);
    RUN_TEST(test_palette_manager_persists_reordered_homepage_curation_through_set_and_get);
    RUN_TEST(test_palette_manager_remove_prunes_homepage_curation_and_persists_result);
    return UNITY_END();
}

int run_test_a5_palette_manager()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}