#include "../support/include/ConsolidatedNativeSuite.h"

#include <ArduinoJson.h>

#include <string>

#include <unity.h>

#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/SceneManager.h"
#include "platform/HttpServerAdvancedCompat.h"

using PicoLED::ConfigurationManager;
using PicoLED::SceneAbstractParameterDescriptor;
using PicoLED::SceneDefinitionRecord;
using PicoLED::SceneManager;
using PicoLED::SceneScalarValue;
using PicoLED::SceneStageParameter;
using PicoLED::SceneStageRecord;
using PicoLED::Test::HostFsFixture;

namespace
{

ConfigurationManager makeConfigManager(HostFsFixture& fixture)
{
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(configManager.begin());
    return configManager;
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

SceneDefinitionRecord makeSceneRecord(const std::string_view id, const std::string_view displayName,
                                      const std::string_view effectId = "colorloop")
{
    SceneDefinitionRecord record;
    record.id = std::string(id);
    record.displayName = std::string(displayName);
    record.description = "Demo scene";
    record.tags = {"ambient"};
    record.version = 1;

    SceneAbstractParameterDescriptor speed;
    speed.id = "speed";
    speed.displayName = "Speed";
    speed.type = PicoLED::SceneAbstractParameterType::Slider;
    speed.minValue = 1;
    speed.maxValue = 10;
    speed.defaultValue = 5;
    record.abstractParameters.push_back(std::move(speed));

    SceneStageRecord stage;
    stage.stageIndex = 0;
    stage.effectId = std::string(effectId);
    stage.parameters.push_back(SceneStageParameter{"scale_palette", SceneScalarValue{false}});
    record.stages.push_back(std::move(stage));

    return record;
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
    writeFile(fixture.filesystem(), "/config/scenes/library/temporal_rainbow_breath",
              makeSceneDocument("temporal_rainbow_breath", "Temporal Rainbow Breath"));
    writeFile(
        fixture.filesystem(), "/config/scenes/curation/homepage",
        R"json({"schemaVersion":1,"kind":"scene-homepage-curation","sceneIds":["temporal_rainbow_breath","missing"]})json");

    ConfigurationManager configManager = makeConfigManager(fixture);
    SceneManager sceneManager(configManager);
    TEST_ASSERT_TRUE(sceneManager.begin());
    TEST_ASSERT_TRUE(sceneManager.ready());
    TEST_ASSERT_EQUAL_UINT32(1, sceneManager.scenes().size());
    const std::optional<SceneDefinitionRecord> scene = sceneManager.findScene("temporal_rainbow_breath");
    TEST_ASSERT_TRUE(scene.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, scene->abstractParameters.size());
    TEST_ASSERT_EQUAL_UINT32(1, scene->stages.size());
    TEST_ASSERT_EQUAL_STRING("speed", scene->abstractParameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("colorloop", scene->stages[0].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, sceneManager.homepageSceneIds().size());
    TEST_ASSERT_EQUAL_STRING("temporal_rainbow_breath", sceneManager.homepageSceneIds()[0].c_str());
}

void test_scene_manager_rejects_invalid_scene_document_mutations()
{
    HostFsFixture fixture;
    ConfigurationManager configManager = makeConfigManager(fixture);
    SceneManager sceneManager(configManager);
    JsonDocument document;
    SceneDefinitionRecord record;

    TEST_ASSERT_TRUE(sceneManager.begin());
    TEST_ASSERT_NOT_EQUAL(DeserializationError::Ok, deserializeJson(document, "not-json"));

    TEST_ASSERT_TRUE(
        deserializeJson(
            document,
            R"json({"schemaVersion":1,"kind":"scene-definition","id":"Bad Id","displayName":"Bad","version":1,"abstractParameters":[],"stages":[]})json") ==
        DeserializationError::Ok);
    TEST_ASSERT_FALSE(SceneManager::parseSceneDocument(document, record));

    TEST_ASSERT_TRUE(
        deserializeJson(
            document,
            R"json({"schemaVersion":1,"kind":"scene-definition","id":"good-id","displayName":"","version":1,"abstractParameters":[],"stages":[]})json") ==
        DeserializationError::Ok);
    TEST_ASSERT_FALSE(SceneManager::parseSceneDocument(document, record));

    TEST_ASSERT_TRUE(
        deserializeJson(
            document,
            R"json({"schemaVersion":1,"kind":"scene-definition","id":"good-id","displayName":"Good","version":1,"abstractParameters":[{"id":"waveform","displayName":"Waveform","type":"Lookup","builtInType":"missing","defaultChoice":0}],"stages":[{"stageIndex":0,"effectId":"colorloop","parameters":{"scale_palette":false}}]})json") ==
        DeserializationError::Ok);
    TEST_ASSERT_FALSE(SceneManager::parseSceneDocument(document, record));
}

void test_scene_manager_exposes_builtin_lookup_definitions()
{
    const std::span<const PicoLED::SceneBuiltInLookupDefinition> builtIns = SceneManager::builtInLookups();
    TEST_ASSERT_EQUAL_UINT32(1, builtIns.size());
    TEST_ASSERT_EQUAL_STRING("waveform", std::string(builtIns[0].builtInType).c_str());
    TEST_ASSERT_EQUAL_UINT32(5, builtIns[0].choices.size());
    TEST_ASSERT_EQUAL_STRING("Sine", builtIns[0].choices[0].displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("sine", std::get<std::string>(builtIns[0].choices[0].value).c_str());

    const std::span<const PicoLED::SceneLookupChoice> waveformChoices = SceneManager::builtInLookupChoices("waveform");
    TEST_ASSERT_EQUAL_UINT32(5, waveformChoices.size());
    TEST_ASSERT_TRUE(SceneManager::builtInLookupChoices("missing").empty());
}

void test_scene_manager_persists_scene_upserts_and_reloads_library_state()
{
    HostFsFixture fixture;
    ConfigurationManager configManager = makeConfigManager(fixture);
    SceneManager sceneManager(configManager);

    TEST_ASSERT_TRUE(sceneManager.begin());
    TEST_ASSERT_EQUAL_UINT32(1, sceneManager.libraryVersion());
    TEST_ASSERT_TRUE(sceneManager.upsertScene(makeSceneRecord("aurora_slow_rise", "Aurora Slow Rise")));
    TEST_ASSERT_EQUAL_UINT32(2, sceneManager.libraryVersion());
    TEST_ASSERT_TRUE(sceneManager.findScene("aurora_slow_rise").has_value());

    SceneManager reloadedManager(configManager);
    TEST_ASSERT_TRUE(reloadedManager.begin());
    const auto record = reloadedManager.findScene("aurora_slow_rise");
    TEST_ASSERT_TRUE(record.has_value());
    TEST_ASSERT_EQUAL_STRING("Aurora Slow Rise", record->displayName.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, record->abstractParameters.size());
    TEST_ASSERT_EQUAL_UINT32(1, record->stages.size());
}

void test_scene_manager_remove_prunes_homepage_curation_and_persists_result()
{
    HostFsFixture fixture;
    ConfigurationManager configManager = makeConfigManager(fixture);
    SceneManager sceneManager(configManager);

    TEST_ASSERT_TRUE(sceneManager.begin());
    TEST_ASSERT_TRUE(sceneManager.upsertScene(makeSceneRecord("aurora_slow_rise", "Aurora Slow Rise")));
    TEST_ASSERT_TRUE(sceneManager.upsertScene(makeSceneRecord("sunset_wave", "Sunset Wave")));
    TEST_ASSERT_TRUE(
        sceneManager.setHomepageSceneIds({"aurora_slow_rise", "sunset_wave", "aurora_slow_rise", "missing"}));
    TEST_ASSERT_EQUAL_UINT32(2, sceneManager.homepageSceneIds().size());

    TEST_ASSERT_TRUE(sceneManager.removeScene("aurora_slow_rise"));
    TEST_ASSERT_FALSE(sceneManager.findScene("aurora_slow_rise").has_value());
    TEST_ASSERT_EQUAL_UINT32(1, sceneManager.homepageSceneIds().size());
    TEST_ASSERT_EQUAL_STRING("sunset_wave", sceneManager.homepageSceneIds()[0].c_str());

    SceneManager reloadedManager(configManager);
    TEST_ASSERT_TRUE(reloadedManager.begin());
    TEST_ASSERT_FALSE(reloadedManager.findScene("aurora_slow_rise").has_value());
    TEST_ASSERT_EQUAL_UINT32(1, reloadedManager.homepageSceneIds().size());
    TEST_ASSERT_EQUAL_STRING("sunset_wave", reloadedManager.homepageSceneIds()[0].c_str());
}

void test_scene_manager_parses_stage_parameters_without_abstract_parameters()
{
    // Scene with no abstract parameters but with concrete stage parameter bindings
    constexpr auto json = R"json({
        "schemaVersion":1,"kind":"scene-definition","id":"test-stage-params",
        "displayName":"Test","description":"","tags":[],"version":1,
        "abstractParameters":[],
        "stages":[{"stageIndex":0,"effectId":"effects.core.default","parameters":{
            "scroll_rate":5,
            "wrap_mode":"mirror",
            "scale_palette":true,
            "palette_step":0
        }}]
    })json";

    JsonDocument doc;
    TEST_ASSERT_TRUE(deserializeJson(doc, json) == DeserializationError::Ok);

    SceneDefinitionRecord record;
    TEST_ASSERT_TRUE(SceneManager::parseSceneDocument(doc, record));
    TEST_ASSERT_EQUAL_UINT32(0, record.abstractParameters.size());
    TEST_ASSERT_EQUAL_UINT32(1, record.stages.size());
    TEST_ASSERT_EQUAL_UINT32(4, record.stages[0].parameters.size());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_scene_manager_loads_persisted_scene_records_and_homepage_curation_on_begin);
    RUN_TEST(test_scene_manager_rejects_invalid_scene_document_mutations);
    RUN_TEST(test_scene_manager_exposes_builtin_lookup_definitions);
    RUN_TEST(test_scene_manager_persists_scene_upserts_and_reloads_library_state);
    RUN_TEST(test_scene_manager_remove_prunes_homepage_curation_and_persists_result);
    RUN_TEST(test_scene_manager_parses_stage_parameters_without_abstract_parameters);
    return UNITY_END();
}

int run_test_a5_scene_manager()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}