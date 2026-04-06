#include "../support/include/ConsolidatedNativeSuite.h"

#include <string>

#include <unity.h>

#include "HostFsFixture.h"
#include "kernel/SceneManager.h"
#include "platform/HttpServerAdvancedCompat.h"

using PicoLED::SceneManager;
using PicoLED::Test::HostFsFixture;

namespace
{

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

    PicoLED::FileHandle file = filesystem.open(fullPath, PicoLED::FileOpenMode::Write);
    TEST_ASSERT_TRUE(file != nullptr);
    const auto* bytes = reinterpret_cast<const uint8_t*>(content.data());
    TEST_ASSERT_EQUAL_UINT32(content.size(),
                             file->write(HttpServerAdvanced::span<const uint8_t>(bytes, content.size())));
    file->flush();
    file->close();
}

std::string makeSceneDocument(const std::string_view id, const std::string_view displayName,
                              const std::string_view effectId = "colorloop")
{
    return std::string("{\"schemaVersion\":1,\"kind\":\"scene-definition\",\"id\":\"") + std::string(id) +
           "\",\"displayName\":\"" + std::string(displayName) +
           "\",\"description\":\"Demo "
           "scene\",\"tags\":[\"ambient\"],\"version\":1,\"abstractParameters\":[{\"id\":\"speed\",\"displayName\":"
           "\"Speed\",\"type\":\"Slider\",\"minValue\":1,\"maxValue\":10,\"defaultValue\":5}],\"stages\":[{"
           "\"stageIndex\":0,\"effectId\":\"" +
           std::string(effectId) + "\",\"parameters\":{\"scale_palette\":false}}]}";
}

} // namespace

static void localSetUp()
{
}

static void localTearDown()
{
}

void test_scene_manager_loads_persisted_scene_records_and_homepage_curation_on_begin()
{
    HostFsFixture fixture;
    writeFile(fixture.filesystem(), "preset-store/scenes/library/temporal_rainbow_breath",
              makeSceneDocument("temporal_rainbow_breath", "Temporal Rainbow Breath"));
    writeFile(
        fixture.filesystem(), "preset-store/scenes/curation/homepage",
        R"json({"schemaVersion":1,"kind":"scene-homepage-curation","sceneIds":["temporal_rainbow_breath","missing"]})json");

    SceneManager sceneManager(fixture.filesystem());
    TEST_ASSERT_TRUE(sceneManager.begin());
    TEST_ASSERT_TRUE(sceneManager.ready());
    TEST_ASSERT_EQUAL_UINT32(1, sceneManager.scenes().size());
    TEST_ASSERT_NOT_NULL(sceneManager.findScene("temporal_rainbow_breath"));
    TEST_ASSERT_EQUAL_UINT32(1, sceneManager.homepageSceneIds().size());
    TEST_ASSERT_EQUAL_STRING("temporal_rainbow_breath", sceneManager.homepageSceneIds()[0].c_str());
}

void test_scene_manager_rejects_invalid_scene_document_mutations()
{
    HostFsFixture fixture;
    SceneManager sceneManager(fixture.filesystem());

    TEST_ASSERT_TRUE(sceneManager.begin());
    TEST_ASSERT_FALSE(sceneManager.upsertSceneDocument("not-json"));
    TEST_ASSERT_FALSE(sceneManager.upsertSceneDocument(
        R"json({"schemaVersion":1,"kind":"scene-definition","id":"Bad Id","displayName":"Bad","version":1,"abstractParameters":[],"stages":[]})json"));
    TEST_ASSERT_FALSE(sceneManager.upsertSceneDocument(
        R"json({"schemaVersion":1,"kind":"scene-definition","id":"good-id","displayName":"","version":1,"abstractParameters":[],"stages":[]})json"));
}

void test_scene_manager_persists_scene_upserts_and_reloads_library_state()
{
    HostFsFixture fixture;
    SceneManager sceneManager(fixture.filesystem());

    TEST_ASSERT_TRUE(sceneManager.begin());
    TEST_ASSERT_EQUAL_UINT32(1, sceneManager.libraryVersion());
    TEST_ASSERT_TRUE(sceneManager.upsertSceneDocument(makeSceneDocument("aurora_slow_rise", "Aurora Slow Rise")));
    TEST_ASSERT_EQUAL_UINT32(2, sceneManager.libraryVersion());
    TEST_ASSERT_NOT_NULL(sceneManager.findScene("aurora_slow_rise"));

    SceneManager reloadedManager(fixture.filesystem());
    TEST_ASSERT_TRUE(reloadedManager.begin());
    const auto* record = reloadedManager.findScene("aurora_slow_rise");
    TEST_ASSERT_NOT_NULL(record);
    TEST_ASSERT_EQUAL_STRING("Aurora Slow Rise", record->displayName.c_str());
}

void test_scene_manager_remove_prunes_homepage_curation_and_persists_result()
{
    HostFsFixture fixture;
    SceneManager sceneManager(fixture.filesystem());

    TEST_ASSERT_TRUE(sceneManager.begin());
    TEST_ASSERT_TRUE(sceneManager.upsertSceneDocument(makeSceneDocument("aurora_slow_rise", "Aurora Slow Rise")));
    TEST_ASSERT_TRUE(sceneManager.upsertSceneDocument(makeSceneDocument("sunset_wave", "Sunset Wave")));
    TEST_ASSERT_TRUE(
        sceneManager.setHomepageSceneIds({"aurora_slow_rise", "sunset_wave", "aurora_slow_rise", "missing"}));
    TEST_ASSERT_EQUAL_UINT32(2, sceneManager.homepageSceneIds().size());

    TEST_ASSERT_TRUE(sceneManager.removeScene("aurora_slow_rise"));
    TEST_ASSERT_NULL(sceneManager.findScene("aurora_slow_rise"));
    TEST_ASSERT_EQUAL_UINT32(1, sceneManager.homepageSceneIds().size());
    TEST_ASSERT_EQUAL_STRING("sunset_wave", sceneManager.homepageSceneIds()[0].c_str());

    SceneManager reloadedManager(fixture.filesystem());
    TEST_ASSERT_TRUE(reloadedManager.begin());
    TEST_ASSERT_NULL(reloadedManager.findScene("aurora_slow_rise"));
    TEST_ASSERT_EQUAL_UINT32(1, reloadedManager.homepageSceneIds().size());
    TEST_ASSERT_EQUAL_STRING("sunset_wave", reloadedManager.homepageSceneIds()[0].c_str());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_scene_manager_loads_persisted_scene_records_and_homepage_curation_on_begin);
    RUN_TEST(test_scene_manager_rejects_invalid_scene_document_mutations);
    RUN_TEST(test_scene_manager_persists_scene_upserts_and_reloads_library_state);
    RUN_TEST(test_scene_manager_remove_prunes_homepage_curation_and_persists_result);
    return UNITY_END();
}

int run_test_a5_scene_manager()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}