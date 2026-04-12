#include "../support/include/ConsolidatedNativeSuite.h"

#include <ArduinoJson.h>

#include <cmath>
#include <string>

#include <LumaLinkPlatform.h>
#include <unity.h>

#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "modules/effects_core/firmware/scenes/SceneManager.h"

using lumalink::ConfigurationManager;
using lumalink::SceneAbstractParameterDescriptor;
using lumalink::SceneDefinitionRecord;
using lumalink::SceneExpressionValue;
using lumalink::SceneLookupChoice;
using lumalink::SceneManager;
using lumalink::SceneReferenceValue;
using lumalink::SceneScalarValue;
using lumalink::SceneStageParameter;
using lumalink::SceneStageRecord;
using lumalink::test::HostFsFixture;

namespace
{

ConfigurationManager makeConfigManager(HostFsFixture& fixture)
{
    ConfigurationManager configManager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(configManager.begin());
    return configManager;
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

SceneDefinitionRecord makeSceneRecord(const std::string_view id, const std::string_view displayName,
                                      const std::string_view effectId = "colorloop");

std::string makeSceneDocument(const std::string_view id, const std::string_view displayName,
                              const std::string_view effectId = "colorloop")
{
    JsonDocument document;
    TEST_ASSERT_TRUE(SceneManager::serializeSceneDocument(makeSceneRecord(id, displayName, effectId), document));

    std::string payload;
    serializeJson(document, payload);
    return payload;
}

std::vector<uint8_t> makeSceneDocumentBytes(const std::string_view id, const std::string_view displayName,
                                            const std::string_view effectId = "colorloop")
{
    JsonDocument document;
    TEST_ASSERT_TRUE(SceneManager::serializeSceneDocument(makeSceneRecord(id, displayName, effectId), document));

    const std::size_t contentSize = measureMsgPack(document);
    std::vector<uint8_t> content(contentSize);
    const std::size_t bytesWritten = serializeMsgPack(document, content.data(), content.size());
    TEST_ASSERT_EQUAL_UINT32(content.size(), bytesWritten);
    return content;
}

std::vector<uint8_t> makeHomepageSceneCurationDocument(std::initializer_list<const char*> sceneIds)
{
    JsonDocument document;
    JsonObject root = document.to<JsonObject>();
    root["schemaVersion"] = 1;
    root["kind"] = "scene-homepage-curation";
    JsonArray ids = root["sceneIds"].to<JsonArray>();
    for (const char* sceneId : sceneIds)
    {
        ids.add(sceneId);
    }

    const std::size_t contentSize = measureMsgPack(document);
    std::vector<uint8_t> content(contentSize);
    const std::size_t bytesWritten = serializeMsgPack(document, content.data(), content.size());
    TEST_ASSERT_EQUAL_UINT32(content.size(), bytesWritten);
    return content;
}

SceneDefinitionRecord makeSceneRecord(const std::string_view id, const std::string_view displayName,
                                      const std::string_view effectId)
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
    speed.type = lumalink::SceneAbstractParameterType::Slider;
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

SceneDefinitionRecord makeComprehensiveSceneRecord()
{
    SceneDefinitionRecord record;
    record.id = "kinetic-sunrise";
    record.displayName = "Kinetic Sunrise";
    record.description = "Exercises the full scene document contract.";
    record.tags = {"ambient", "layered", "demo"};
    record.version = 7;

    SceneAbstractParameterDescriptor intensity;
    intensity.id = "intensity";
    intensity.displayName = "Intensity";
    intensity.type = lumalink::SceneAbstractParameterType::Slider;
    intensity.minValue = 1;
    intensity.maxValue = 10;
    intensity.defaultValue = 6;
    intensity.unit = "%";
    intensity.icon = "gauge";
    record.abstractParameters.push_back(std::move(intensity));

    SceneAbstractParameterDescriptor mirror;
    mirror.id = "mirror";
    mirror.displayName = "Mirror";
    mirror.type = lumalink::SceneAbstractParameterType::Toggle;
    mirror.defaultValue = 1;
    mirror.icon = "flip";
    record.abstractParameters.push_back(std::move(mirror));

    SceneAbstractParameterDescriptor blendMode;
    blendMode.id = "blend_mode";
    blendMode.displayName = "Blend Mode";
    blendMode.type = lumalink::SceneAbstractParameterType::Lookup;
    blendMode.choices = {
        SceneLookupChoice{"Soft", std::string("soft")},
        SceneLookupChoice{"Add", int32_t(2)},
        SceneLookupChoice{"Bias", 1.5},
    };
    blendMode.defaultChoice = 2;
    blendMode.icon = "palette";
    record.abstractParameters.push_back(std::move(blendMode));

    SceneAbstractParameterDescriptor waveform;
    waveform.id = "waveform";
    waveform.displayName = "Waveform";
    waveform.type = lumalink::SceneAbstractParameterType::Lookup;
    waveform.builtInType = "waveform";
    waveform.defaultChoice = 4;
    waveform.icon = "wave";
    record.abstractParameters.push_back(std::move(waveform));

    SceneStageRecord baseStage;
    baseStage.stageIndex = 0;
    baseStage.effectId = "effects.core.default";
    baseStage.parameters = {
        SceneStageParameter{"speed", SceneScalarValue{5}},
        SceneStageParameter{"gain", SceneScalarValue{1.5}},
        SceneStageParameter{"enabled", SceneScalarValue{true}},
        SceneStageParameter{"mode", SceneScalarValue{std::string("soft")}},
        SceneStageParameter{"phase", SceneExpressionValue{"tick * 2"}},
        SceneStageParameter{"waveform", SceneReferenceValue{"waveform"}},
    };
    record.stages.push_back(std::move(baseStage));

    SceneStageRecord overlayStage;
    overlayStage.stageIndex = 1;
    overlayStage.effectId = "effects.overlay.sparkle";
    overlayStage.parameters = {
        SceneStageParameter{"density", SceneScalarValue{3}},
        SceneStageParameter{"mirror", SceneReferenceValue{"mirror"}},
        SceneStageParameter{"threshold", SceneExpressionValue{"intensity + 1"}},
    };
    record.stages.push_back(std::move(overlayStage));

    return record;
}

void assertComprehensiveSceneRecord(const SceneDefinitionRecord& record)
{
    TEST_ASSERT_EQUAL_STRING("kinetic-sunrise", record.id.c_str());
    TEST_ASSERT_EQUAL_STRING("Kinetic Sunrise", record.displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("Exercises the full scene document contract.", record.description.c_str());
    TEST_ASSERT_EQUAL_UINT32(3, record.tags.size());
    TEST_ASSERT_EQUAL_STRING("ambient", record.tags[0].c_str());
    TEST_ASSERT_EQUAL_STRING("layered", record.tags[1].c_str());
    TEST_ASSERT_EQUAL_STRING("demo", record.tags[2].c_str());
    TEST_ASSERT_EQUAL_UINT32(7, record.version);

    TEST_ASSERT_EQUAL_UINT32(4, record.abstractParameters.size());
    const SceneAbstractParameterDescriptor& intensity = record.abstractParameters[0];
    TEST_ASSERT_EQUAL_STRING("intensity", intensity.id.c_str());
    TEST_ASSERT_TRUE(intensity.type == lumalink::SceneAbstractParameterType::Slider);
    TEST_ASSERT_TRUE(intensity.minValue.has_value());
    TEST_ASSERT_EQUAL_INT32(1, *intensity.minValue);
    TEST_ASSERT_TRUE(intensity.maxValue.has_value());
    TEST_ASSERT_EQUAL_INT32(10, *intensity.maxValue);
    TEST_ASSERT_TRUE(intensity.defaultValue.has_value());
    TEST_ASSERT_EQUAL_INT32(6, *intensity.defaultValue);
    TEST_ASSERT_TRUE(intensity.unit.has_value());
    TEST_ASSERT_EQUAL_STRING("%", intensity.unit->c_str());
    TEST_ASSERT_TRUE(intensity.icon.has_value());
    TEST_ASSERT_EQUAL_STRING("gauge", intensity.icon->c_str());

    const SceneAbstractParameterDescriptor& mirror = record.abstractParameters[1];
    TEST_ASSERT_EQUAL_STRING("mirror", mirror.id.c_str());
    TEST_ASSERT_TRUE(mirror.type == lumalink::SceneAbstractParameterType::Toggle);
    TEST_ASSERT_TRUE(mirror.defaultValue.has_value());
    TEST_ASSERT_EQUAL_INT32(1, *mirror.defaultValue);
    TEST_ASSERT_TRUE(mirror.icon.has_value());
    TEST_ASSERT_EQUAL_STRING("flip", mirror.icon->c_str());

    const SceneAbstractParameterDescriptor& blendMode = record.abstractParameters[2];
    TEST_ASSERT_EQUAL_STRING("blend_mode", blendMode.id.c_str());
    TEST_ASSERT_TRUE(blendMode.type == lumalink::SceneAbstractParameterType::Lookup);
    TEST_ASSERT_EQUAL_UINT32(3, blendMode.choices.size());
    TEST_ASSERT_TRUE(blendMode.defaultChoice.has_value());
    TEST_ASSERT_EQUAL_UINT32(2, *blendMode.defaultChoice);
    TEST_ASSERT_TRUE(std::holds_alternative<std::string>(blendMode.choices[0].value));
    TEST_ASSERT_EQUAL_STRING("soft", std::get<std::string>(blendMode.choices[0].value).c_str());
    TEST_ASSERT_TRUE(std::holds_alternative<int32_t>(blendMode.choices[1].value));
    TEST_ASSERT_EQUAL_INT32(2, std::get<int32_t>(blendMode.choices[1].value));
    TEST_ASSERT_TRUE(std::holds_alternative<double>(blendMode.choices[2].value));
    TEST_ASSERT_TRUE(std::abs(std::get<double>(blendMode.choices[2].value) - 1.5) < 0.0001);

    const SceneAbstractParameterDescriptor& waveform = record.abstractParameters[3];
    TEST_ASSERT_EQUAL_STRING("waveform", waveform.id.c_str());
    TEST_ASSERT_TRUE(waveform.type == lumalink::SceneAbstractParameterType::Lookup);
    TEST_ASSERT_TRUE(waveform.builtInType.has_value());
    TEST_ASSERT_EQUAL_STRING("waveform", waveform.builtInType->c_str());
    TEST_ASSERT_TRUE(waveform.defaultChoice.has_value());
    TEST_ASSERT_EQUAL_UINT32(4, *waveform.defaultChoice);
    TEST_ASSERT_TRUE(waveform.choices.empty());

    TEST_ASSERT_EQUAL_UINT32(2, record.stages.size());
    const SceneStageRecord& baseStage = record.stages[0];
    TEST_ASSERT_EQUAL_UINT32(0, baseStage.stageIndex);
    TEST_ASSERT_EQUAL_STRING("effects.core.default", baseStage.effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(6, baseStage.parameters.size());
    TEST_ASSERT_EQUAL_STRING("speed", baseStage.parameters[0].parameterId.c_str());
    TEST_ASSERT_TRUE(std::holds_alternative<SceneScalarValue>(baseStage.parameters[0].value));
    TEST_ASSERT_EQUAL_INT32(5, std::get<int32_t>(std::get<SceneScalarValue>(baseStage.parameters[0].value)));
    TEST_ASSERT_EQUAL_STRING("gain", baseStage.parameters[1].parameterId.c_str());
    TEST_ASSERT_TRUE(std::holds_alternative<SceneScalarValue>(baseStage.parameters[1].value));
    TEST_ASSERT_TRUE(std::abs(std::get<double>(std::get<SceneScalarValue>(baseStage.parameters[1].value)) - 1.5) <
                     0.0001);
    TEST_ASSERT_EQUAL_STRING("enabled", baseStage.parameters[2].parameterId.c_str());
    TEST_ASSERT_TRUE(std::holds_alternative<SceneScalarValue>(baseStage.parameters[2].value));
    TEST_ASSERT_TRUE(std::get<bool>(std::get<SceneScalarValue>(baseStage.parameters[2].value)));
    TEST_ASSERT_EQUAL_STRING("mode", baseStage.parameters[3].parameterId.c_str());
    TEST_ASSERT_TRUE(std::holds_alternative<SceneScalarValue>(baseStage.parameters[3].value));
    TEST_ASSERT_EQUAL_STRING("soft",
                             std::get<std::string>(std::get<SceneScalarValue>(baseStage.parameters[3].value)).c_str());
    TEST_ASSERT_EQUAL_STRING("phase", baseStage.parameters[4].parameterId.c_str());
    TEST_ASSERT_TRUE(std::holds_alternative<SceneExpressionValue>(baseStage.parameters[4].value));
    TEST_ASSERT_EQUAL_STRING("tick * 2",
                             std::get<SceneExpressionValue>(baseStage.parameters[4].value).expression.c_str());
    TEST_ASSERT_EQUAL_STRING("waveform", baseStage.parameters[5].parameterId.c_str());
    TEST_ASSERT_TRUE(std::holds_alternative<SceneReferenceValue>(baseStage.parameters[5].value));
    TEST_ASSERT_EQUAL_STRING("waveform",
                             std::get<SceneReferenceValue>(baseStage.parameters[5].value).parameterId.c_str());

    const SceneStageRecord& overlayStage = record.stages[1];
    TEST_ASSERT_EQUAL_UINT32(1, overlayStage.stageIndex);
    TEST_ASSERT_EQUAL_STRING("effects.overlay.sparkle", overlayStage.effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(3, overlayStage.parameters.size());
    TEST_ASSERT_EQUAL_STRING("density", overlayStage.parameters[0].parameterId.c_str());
    TEST_ASSERT_EQUAL_INT32(3, std::get<int32_t>(std::get<SceneScalarValue>(overlayStage.parameters[0].value)));
    TEST_ASSERT_EQUAL_STRING("mirror", overlayStage.parameters[1].parameterId.c_str());
    TEST_ASSERT_TRUE(std::holds_alternative<SceneReferenceValue>(overlayStage.parameters[1].value));
    TEST_ASSERT_EQUAL_STRING("mirror",
                             std::get<SceneReferenceValue>(overlayStage.parameters[1].value).parameterId.c_str());
    TEST_ASSERT_EQUAL_STRING("threshold", overlayStage.parameters[2].parameterId.c_str());
    TEST_ASSERT_TRUE(std::holds_alternative<SceneExpressionValue>(overlayStage.parameters[2].value));
    TEST_ASSERT_EQUAL_STRING("intensity + 1",
                             std::get<SceneExpressionValue>(overlayStage.parameters[2].value).expression.c_str());
}

void assertComprehensiveSceneDocument(const JsonDocument& document)
{
    JsonObjectConst root = document.as<JsonObjectConst>();
    TEST_ASSERT_FALSE(root.isNull());
    TEST_ASSERT_EQUAL_UINT32(1, root["schemaVersion"] | 0U);
    TEST_ASSERT_EQUAL_STRING("scene-definition", root["kind"] | "");
    TEST_ASSERT_EQUAL_STRING("kinetic-sunrise", root["id"] | "");
    TEST_ASSERT_EQUAL_STRING("Kinetic Sunrise", root["displayName"] | "");
    TEST_ASSERT_EQUAL_STRING("Exercises the full scene document contract.", root["description"] | "");
    TEST_ASSERT_EQUAL_UINT32(7, root["version"] | 0U);

    JsonArrayConst tags = root["tags"].as<JsonArrayConst>();
    TEST_ASSERT_EQUAL_UINT32(3, tags.size());
    TEST_ASSERT_EQUAL_STRING("ambient", tags[0] | "");
    TEST_ASSERT_EQUAL_STRING("layered", tags[1] | "");
    TEST_ASSERT_EQUAL_STRING("demo", tags[2] | "");

    JsonArrayConst abstractParameters = root["abstractParameters"].as<JsonArrayConst>();
    TEST_ASSERT_EQUAL_UINT32(4, abstractParameters.size());
    JsonObjectConst intensity = abstractParameters[0].as<JsonObjectConst>();
    TEST_ASSERT_EQUAL_STRING("Slider", intensity["type"] | "");
    TEST_ASSERT_EQUAL_INT32(1, intensity["minValue"] | 0);
    TEST_ASSERT_EQUAL_INT32(10, intensity["maxValue"] | 0);
    TEST_ASSERT_EQUAL_INT32(6, intensity["defaultValue"] | 0);
    TEST_ASSERT_EQUAL_STRING("%", intensity["unit"] | "");
    TEST_ASSERT_EQUAL_STRING("gauge", intensity["icon"] | "");

    JsonObjectConst mirror = abstractParameters[1].as<JsonObjectConst>();
    TEST_ASSERT_EQUAL_STRING("Toggle", mirror["type"] | "");
    TEST_ASSERT_EQUAL_INT32(1, mirror["defaultValue"] | 0);
    TEST_ASSERT_EQUAL_STRING("flip", mirror["icon"] | "");

    JsonObjectConst blendMode = abstractParameters[2].as<JsonObjectConst>();
    TEST_ASSERT_EQUAL_STRING("Lookup", blendMode["type"] | "");
    TEST_ASSERT_EQUAL_UINT32(2, blendMode["defaultChoice"] | 0U);
    JsonArrayConst blendChoices = blendMode["choices"].as<JsonArrayConst>();
    TEST_ASSERT_EQUAL_UINT32(3, blendChoices.size());
    TEST_ASSERT_EQUAL_STRING("Soft", blendChoices[0]["displayName"] | "");
    TEST_ASSERT_EQUAL_STRING("Add", blendChoices[1]["displayName"] | "");
    TEST_ASSERT_EQUAL_STRING("Bias", blendChoices[2]["displayName"] | "");

    JsonObjectConst waveform = abstractParameters[3].as<JsonObjectConst>();
    TEST_ASSERT_EQUAL_STRING("Lookup", waveform["type"] | "");
    TEST_ASSERT_EQUAL_STRING("waveform", waveform["builtInType"] | "");
    TEST_ASSERT_EQUAL_UINT32(4, waveform["defaultChoice"] | 0U);
    JsonArrayConst waveformChoices = waveform["choices"].as<JsonArrayConst>();
    TEST_ASSERT_EQUAL_UINT32(0, waveformChoices.size());

    JsonArrayConst stages = root["stages"].as<JsonArrayConst>();
    TEST_ASSERT_EQUAL_UINT32(2, stages.size());
    JsonObjectConst baseStage = stages[0].as<JsonObjectConst>();
    TEST_ASSERT_EQUAL_UINT32(0, baseStage["stageIndex"] | 0U);
    TEST_ASSERT_EQUAL_STRING("effects.core.default", baseStage["effectId"] | "");
    JsonArrayConst baseParameters = baseStage["parameters"].as<JsonArrayConst>();
    TEST_ASSERT_EQUAL_UINT32(6, baseParameters.size());
    TEST_ASSERT_EQUAL_STRING("speed", baseParameters[0]["parameterId"] | "");
    TEST_ASSERT_EQUAL_INT32(5, baseParameters[0]["value"] | 0);
    TEST_ASSERT_EQUAL_STRING("gain", baseParameters[1]["parameterId"] | "");
    TEST_ASSERT_TRUE(std::abs((baseParameters[1]["value"] | 0.0) - 1.5) < 0.0001);
    TEST_ASSERT_EQUAL_STRING("enabled", baseParameters[2]["parameterId"] | "");
    TEST_ASSERT_TRUE(baseParameters[2]["value"] | false);
    TEST_ASSERT_EQUAL_STRING("mode", baseParameters[3]["parameterId"] | "");
    TEST_ASSERT_EQUAL_STRING("soft", baseParameters[3]["value"] | "");
    TEST_ASSERT_EQUAL_STRING("phase", baseParameters[4]["parameterId"] | "");
    TEST_ASSERT_EQUAL_STRING("tick * 2", baseParameters[4]["value"]["expr"] | "");
    TEST_ASSERT_EQUAL_STRING("waveform", baseParameters[5]["parameterId"] | "");
    TEST_ASSERT_EQUAL_STRING("waveform", baseParameters[5]["value"]["ref"] | "");

    JsonObjectConst overlayStage = stages[1].as<JsonObjectConst>();
    TEST_ASSERT_EQUAL_UINT32(1, overlayStage["stageIndex"] | 0U);
    TEST_ASSERT_EQUAL_STRING("effects.overlay.sparkle", overlayStage["effectId"] | "");
    JsonArrayConst overlayParameters = overlayStage["parameters"].as<JsonArrayConst>();
    TEST_ASSERT_EQUAL_UINT32(3, overlayParameters.size());
    TEST_ASSERT_EQUAL_STRING("density", overlayParameters[0]["parameterId"] | "");
    TEST_ASSERT_EQUAL_INT32(3, overlayParameters[0]["value"] | 0);
    TEST_ASSERT_EQUAL_STRING("mirror", overlayParameters[1]["parameterId"] | "");
    TEST_ASSERT_EQUAL_STRING("mirror", overlayParameters[1]["value"]["ref"] | "");
    TEST_ASSERT_EQUAL_STRING("threshold", overlayParameters[2]["parameterId"] | "");
    TEST_ASSERT_EQUAL_STRING("intensity + 1", overlayParameters[2]["value"]["expr"] | "");

    std::string payload;
    serializeJson(document, payload);
    TEST_ASSERT_TRUE(payload.find("\"parameterId\":\"mode\"") != std::string::npos);
    TEST_ASSERT_TRUE(payload.find("\"value\":\"soft\"") != std::string::npos);
    TEST_ASSERT_TRUE(payload.find("\"value\":2") != std::string::npos);
    TEST_ASSERT_TRUE(payload.find("\"value\":1.5") != std::string::npos);
    TEST_ASSERT_TRUE(payload.find("\"parameterId\":\"phase\"") != std::string::npos);
    TEST_ASSERT_TRUE(payload.find("\"value\":{\"expr\":\"tick * 2\"}") != std::string::npos);
    TEST_ASSERT_TRUE(payload.find("\"parameterId\":\"waveform\"") != std::string::npos);
    TEST_ASSERT_TRUE(payload.find("\"value\":{\"ref\":\"waveform\"}") != std::string::npos);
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
    const std::vector<uint8_t> sceneDocument =
        makeSceneDocumentBytes("temporal_rainbow_breath", "Temporal Rainbow Breath");
    const std::vector<uint8_t> homepageDocument =
        makeHomepageSceneCurationDocument({"temporal_rainbow_breath", "missing"});
    writeFile(fixture.filesystem(), "/config/scenes/library/temporal_rainbow_breath",
              std::span<const uint8_t>(sceneDocument.data(), sceneDocument.size()));
    writeFile(fixture.filesystem(), "/config/scenes/curation/homepage",
              std::span<const uint8_t>(homepageDocument.data(), homepageDocument.size()));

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
    const std::vector<std::string> homepageSceneIds = sceneManager.homepageSceneIds();
    TEST_ASSERT_EQUAL_UINT32(1, homepageSceneIds.size());
    TEST_ASSERT_EQUAL_STRING("temporal_rainbow_breath", homepageSceneIds[0].c_str());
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
            R"json({"schemaVersion":1,"kind":"scene-definition","id":"good-id","displayName":"Good","description":"","tags":[],"version":1,"abstractParameters":[{"id":"waveform","displayName":"Waveform","type":"Lookup","minValue":null,"maxValue":null,"defaultValue":null,"choices":[],"defaultChoice":0,"builtInType":"missing","unit":null,"icon":null}],"stages":[{"stageIndex":0,"effectId":"colorloop","parameters":[{"parameterId":"scale_palette","value":false}]}]})json") ==
        DeserializationError::Ok);
    TEST_ASSERT_FALSE(SceneManager::parseSceneDocument(document, record));
}

void test_scene_manager_exposes_builtin_lookup_definitions()
{
    const std::span<const lumalink::SceneBuiltInLookupDefinition> builtIns = SceneManager::builtInLookups();
    TEST_ASSERT_EQUAL_UINT32(1, builtIns.size());
    TEST_ASSERT_EQUAL_STRING("waveform", std::string(builtIns[0].builtInType).c_str());
    TEST_ASSERT_EQUAL_UINT32(5, builtIns[0].choices.size());
    TEST_ASSERT_EQUAL_STRING("Sine", builtIns[0].choices[0].displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("sine", std::get<std::string>(builtIns[0].choices[0].value).c_str());

    const std::span<const lumalink::SceneLookupChoice> waveformChoices = SceneManager::builtInLookupChoices("waveform");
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
    std::vector<std::string> homepageSceneIds = sceneManager.homepageSceneIds();
    TEST_ASSERT_EQUAL_UINT32(2, homepageSceneIds.size());

    TEST_ASSERT_TRUE(sceneManager.removeScene("aurora_slow_rise"));
    TEST_ASSERT_FALSE(sceneManager.findScene("aurora_slow_rise").has_value());
    homepageSceneIds = sceneManager.homepageSceneIds();
    TEST_ASSERT_EQUAL_UINT32(1, homepageSceneIds.size());
    TEST_ASSERT_EQUAL_STRING("sunset_wave", homepageSceneIds[0].c_str());

    SceneManager reloadedManager(configManager);
    TEST_ASSERT_TRUE(reloadedManager.begin());
    TEST_ASSERT_FALSE(reloadedManager.findScene("aurora_slow_rise").has_value());
    homepageSceneIds = reloadedManager.homepageSceneIds();
    TEST_ASSERT_EQUAL_UINT32(1, homepageSceneIds.size());
    TEST_ASSERT_EQUAL_STRING("sunset_wave", homepageSceneIds[0].c_str());
}

void test_scene_manager_parses_stage_parameters_without_abstract_parameters()
{
    // Scene with no abstract parameters but with concrete stage parameter bindings
    constexpr auto json = R"json({
        "schemaVersion":1,"kind":"scene-definition","id":"test-stage-params",
        "displayName":"Test","description":"","tags":[],"version":1,
        "abstractParameters":[],
        "stages":[{"stageIndex":0,"effectId":"effects.core.default","parameters":[
            {"parameterId":"scroll_rate","value":5},
            {"parameterId":"wrap_mode","value":"mirror"},
            {"parameterId":"scale_palette","value":true},
            {"parameterId":"palette_step","value":0}
        ]}]
    })json";

    JsonDocument doc;
    TEST_ASSERT_TRUE(deserializeJson(doc, json) == DeserializationError::Ok);

    SceneDefinitionRecord record;
    TEST_ASSERT_TRUE(SceneManager::parseSceneDocument(doc, record));
    TEST_ASSERT_EQUAL_UINT32(0, record.abstractParameters.size());
    TEST_ASSERT_EQUAL_UINT32(1, record.stages.size());
    TEST_ASSERT_EQUAL_UINT32(4, record.stages[0].parameters.size());
}

void test_scene_manager_parse_and_serialize_round_trips_complete_scene_document_schema()
{
    JsonDocument canonical;
    TEST_ASSERT_TRUE(SceneManager::serializeSceneDocument(makeComprehensiveSceneRecord(), canonical));

    std::string json;
    serializeJson(canonical, json);

    JsonDocument input;
    TEST_ASSERT_TRUE(deserializeJson(input, json) == DeserializationError::Ok);

    SceneDefinitionRecord parsed;
    TEST_ASSERT_TRUE(SceneManager::parseSceneDocument(input, parsed));
    assertComprehensiveSceneRecord(parsed);

    JsonDocument serialized;
    TEST_ASSERT_TRUE(SceneManager::serializeSceneDocument(parsed, serialized));
    assertComprehensiveSceneDocument(serialized);

    SceneDefinitionRecord reparsed;
    TEST_ASSERT_TRUE(SceneManager::parseSceneDocument(serialized, reparsed));
    TEST_ASSERT_TRUE(parsed == reparsed);
}

void test_scene_manager_serialize_and_parse_round_trips_complete_scene_record_schema()
{
    const SceneDefinitionRecord record = makeComprehensiveSceneRecord();

    JsonDocument serialized;
    TEST_ASSERT_TRUE(SceneManager::serializeSceneDocument(record, serialized));
    assertComprehensiveSceneDocument(serialized);

    SceneDefinitionRecord reparsed;
    TEST_ASSERT_TRUE(SceneManager::parseSceneDocument(serialized, reparsed));
    assertComprehensiveSceneRecord(reparsed);
    TEST_ASSERT_TRUE(record == reparsed);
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
    RUN_TEST(test_scene_manager_parse_and_serialize_round_trips_complete_scene_document_schema);
    RUN_TEST(test_scene_manager_serialize_and_parse_round_trips_complete_scene_record_schema);
    return UNITY_END();
}

int run_test_a5_scene_manager()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}