#include "kernel/SceneManager.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cctype>
#include <optional>
#include <string_view>
#include <unordered_set>

#include "kernel/PresetValueStore.h"

namespace PicoLED
{

namespace
{

static constexpr std::string_view SceneLibraryStoreKeyPrefix = "scenes/library/";
static constexpr std::string_view HomepageSceneCurationStoreKey = "scenes/curation/homepage";

[[nodiscard]] bool isSceneIdSeparator(const char value)
{
    return value == '-' || value == '.' || value == '_';
}

[[nodiscard]] bool isValidSceneId(const std::string_view id)
{
    if (id.empty())
    {
        return false;
    }

    bool previousSeparator = false;
    for (std::size_t index = 0; index < id.size(); ++index)
    {
        const char current = id[index];
        if (isSceneIdSeparator(current))
        {
            if (index == 0 || index + 1 == id.size() || previousSeparator)
            {
                return false;
            }

            previousSeparator = true;
            continue;
        }

        const unsigned char currentCharacter = static_cast<unsigned char>(current);
        if (std::islower(currentCharacter) == 0 && std::isdigit(currentCharacter) == 0)
        {
            return false;
        }

        previousSeparator = false;
    }

    return true;
}

[[nodiscard]] bool sceneLess(const SceneDefinitionRecord& left, const SceneDefinitionRecord& right)
{
    if (left.displayName != right.displayName)
    {
        return left.displayName < right.displayName;
    }

    return left.id < right.id;
}

} // namespace

SceneManager::SceneManager() = default;

SceneManager::SceneManager(IFileSystem& filesystem) : filesystem_(&filesystem)
{
}

SceneManager::~SceneManager() = default;

bool SceneManager::begin()
{
    if (initialized_)
    {
        return true;
    }

    scenes_.clear();
    homepageSceneIds_.clear();
    libraryVersion_ = 0;

    if (filesystem_ != nullptr)
    {
        PresetValueStore store(*filesystem_);
        if (!store.begin() || !loadSceneDocuments() || !loadHomepageCuration())
        {
            return false;
        }
    }

    sortScenes();
    libraryVersion_ = 1;
    initialized_ = true;
    return true;
}

bool SceneManager::ready() const
{
    return initialized_;
}

uint64_t SceneManager::libraryVersion() const
{
    return libraryVersion_;
}

std::span<const SceneDefinitionRecord> SceneManager::scenes() const
{
    return std::span<const SceneDefinitionRecord>(scenes_.data(), scenes_.size());
}

const SceneDefinitionRecord* SceneManager::findScene(const std::string_view sceneId) const
{
    for (const SceneDefinitionRecord& scene : scenes_)
    {
        if (scene.id == sceneId)
        {
            return &scene;
        }
    }

    return nullptr;
}

std::span<const std::string> SceneManager::homepageSceneIds() const
{
    return std::span<const std::string>(homepageSceneIds_.data(), homepageSceneIds_.size());
}

bool SceneManager::upsertSceneDocument(std::string documentJson)
{
    if (!initialized_ || filesystem_ == nullptr)
    {
        return false;
    }

    SceneDefinitionRecord record;
    if (!parseSceneDocument(documentJson, record))
    {
        return false;
    }

    if (!writeSceneDocument(record))
    {
        return false;
    }

    for (SceneDefinitionRecord& existing : scenes_)
    {
        if (existing.id != record.id)
        {
            continue;
        }

        if (existing == record)
        {
            return true;
        }

        existing = std::move(record);
        sortScenes();
        ++libraryVersion_;
        return true;
    }

    scenes_.push_back(std::move(record));
    sortScenes();
    ++libraryVersion_;
    return true;
}

bool SceneManager::removeScene(const std::string_view sceneId)
{
    if (!initialized_ || filesystem_ == nullptr)
    {
        return false;
    }

    auto iterator = std::find_if(scenes_.begin(), scenes_.end(),
                                 [sceneId](const SceneDefinitionRecord& record) { return record.id == sceneId; });
    if (iterator == scenes_.end())
    {
        return true;
    }

    std::vector<std::string> updatedHomepageIds = homepageSceneIds_;
    updatedHomepageIds.erase(std::remove(updatedHomepageIds.begin(), updatedHomepageIds.end(), std::string(sceneId)),
                             updatedHomepageIds.end());
    if (updatedHomepageIds != homepageSceneIds_ && !writeHomepageCurationDocument(updatedHomepageIds))
    {
        return false;
    }

    PresetValueStore store(*filesystem_);
    if (!store.begin())
    {
        return false;
    }

    if (!store.removeValue(std::string(SceneLibraryStoreKeyPrefix) + std::string(sceneId)))
    {
        return false;
    }

    scenes_.erase(iterator);
    homepageSceneIds_ = std::move(updatedHomepageIds);
    ++libraryVersion_;
    return true;
}

bool SceneManager::setHomepageSceneIds(std::vector<std::string> sceneIds)
{
    if (!initialized_ || filesystem_ == nullptr)
    {
        return false;
    }

    normalizeHomepageSceneIds(sceneIds);
    if (homepageSceneIds_ == sceneIds)
    {
        return true;
    }

    if (!writeHomepageCurationDocument(sceneIds))
    {
        return false;
    }

    homepageSceneIds_ = std::move(sceneIds);
    ++libraryVersion_;
    return true;
}

bool SceneManager::parseSceneDocument(const std::string_view documentJson, SceneDefinitionRecord& record)
{
    JsonDocument document;
    if (deserializeJson(document, documentJson) != DeserializationError::Ok)
    {
        return false;
    }

    JsonObjectConst root = document.as<JsonObjectConst>();
    if (root.isNull())
    {
        return false;
    }

    if ((root["schemaVersion"] | 0) != 1)
    {
        return false;
    }

    const char* kind = root["kind"] | "";
    const char* id = root["id"] | "";
    const char* displayName = root["displayName"] | "";
    const char* description = root["description"] | "";
    const uint32_t version = root["version"] | 0U;
    if (std::string_view(kind) != "scene-definition" || !validateSceneId(id) || displayName[0] == '\0' || version == 0)
    {
        return false;
    }

    JsonArrayConst abstractParameters = root["abstractParameters"].as<JsonArrayConst>();
    JsonArrayConst stages = root["stages"].as<JsonArrayConst>();
    if (abstractParameters.isNull() || stages.isNull())
    {
        return false;
    }

    for (JsonVariantConst parameterVariant : abstractParameters)
    {
        JsonObjectConst parameter = parameterVariant.as<JsonObjectConst>();
        if (parameter.isNull())
        {
            return false;
        }

        const char* parameterId = parameter["id"] | "";
        const char* parameterDisplayName = parameter["displayName"] | "";
        const char* parameterType = parameter["type"] | "";
        if (parameterId[0] == '\0' || parameterDisplayName[0] == '\0' || parameterType[0] == '\0')
        {
            return false;
        }
    }

    uint32_t expectedStageIndex = 0;
    for (JsonVariantConst stageVariant : stages)
    {
        JsonObjectConst stage = stageVariant.as<JsonObjectConst>();
        if (stage.isNull())
        {
            return false;
        }

        if ((stage["stageIndex"] | static_cast<uint32_t>(UINT32_MAX)) != expectedStageIndex)
        {
            return false;
        }

        const char* effectId = stage["effectId"] | "";
        JsonObjectConst parameters = stage["parameters"].as<JsonObjectConst>();
        if (effectId[0] == '\0' || parameters.isNull())
        {
            return false;
        }

        ++expectedStageIndex;
    }

    record.id = id;
    record.displayName = displayName;
    record.description = description;
    record.tags.clear();
    JsonArrayConst tags = root["tags"].as<JsonArrayConst>();
    for (JsonVariantConst tagValue : tags)
    {
        if (!tagValue.is<const char*>())
        {
            return false;
        }

        const char* tag = tagValue | "";
        if (tag[0] != '\0')
        {
            record.tags.push_back(std::string(tag));
        }
    }

    record.version = version;
    record.documentJson.clear();
    serializeJson(document, record.documentJson);
    return true;
}

bool SceneManager::validateSceneId(const std::string_view sceneId)
{
    return isValidSceneId(sceneId);
}

bool SceneManager::loadSceneDocuments()
{
    if (filesystem_ == nullptr)
    {
        return true;
    }

    PresetValueStore store(*filesystem_);
    if (!store.begin())
    {
        return false;
    }

    const std::vector<std::string> keys = store.keys(std::string(SceneLibraryStoreKeyPrefix));
    for (const std::string& key : keys)
    {
        const std::optional<std::string> content = store.getValue(key);
        if (!content.has_value())
        {
            continue;
        }

        SceneDefinitionRecord record;
        if (!parseSceneDocument(*content, record))
        {
            continue;
        }

        const std::string_view keyView(key);
        const std::string_view relativeKey = keyView.substr(SceneLibraryStoreKeyPrefix.size());
        if (relativeKey != record.id || sceneIdExists(record.id))
        {
            continue;
        }

        scenes_.push_back(std::move(record));
    }

    sortScenes();
    return true;
}

bool SceneManager::loadHomepageCuration()
{
    if (filesystem_ == nullptr)
    {
        return true;
    }

    PresetValueStore store(*filesystem_);
    if (!store.begin())
    {
        return false;
    }

    const std::optional<std::string> content = store.getValue(HomepageSceneCurationStoreKey);
    if (!content.has_value())
    {
        homepageSceneIds_.clear();
        return true;
    }

    JsonDocument document;
    if (deserializeJson(document, *content) != DeserializationError::Ok)
    {
        return true;
    }

    JsonObjectConst root = document.as<JsonObjectConst>();
    if (root.isNull() || (root["schemaVersion"] | 0) != 1)
    {
        return true;
    }

    const char* kind = root["kind"] | "";
    if (std::string_view(kind) != "scene-homepage-curation")
    {
        return true;
    }

    homepageSceneIds_.clear();
    JsonArrayConst sceneIds = root["sceneIds"].as<JsonArrayConst>();
    for (JsonVariantConst value : sceneIds)
    {
        if (!value.is<const char*>())
        {
            continue;
        }

        const char* sceneId = value | "";
        if (sceneId[0] != '\0')
        {
            homepageSceneIds_.push_back(std::string(sceneId));
        }
    }

    normalizeHomepageSceneIds(homepageSceneIds_);
    return true;
}

bool SceneManager::writeSceneDocument(const SceneDefinitionRecord& record) const
{
    if (filesystem_ == nullptr)
    {
        return false;
    }

    PresetValueStore store(*filesystem_);
    if (!store.begin())
    {
        return false;
    }

    std::string payload = record.documentJson;
    payload.push_back('\n');
    return store.setValue(std::string(SceneLibraryStoreKeyPrefix) + record.id, payload);
}

bool SceneManager::writeHomepageCurationDocument(const std::vector<std::string>& sceneIds) const
{
    if (filesystem_ == nullptr)
    {
        return false;
    }

    PresetValueStore store(*filesystem_);
    if (!store.begin())
    {
        return false;
    }

    JsonDocument document;
    JsonObject root = document.to<JsonObject>();
    root["schemaVersion"] = 1;
    root["kind"] = "scene-homepage-curation";
    JsonArray ids = root["sceneIds"].to<JsonArray>();
    for (const std::string& sceneId : sceneIds)
    {
        ids.add(sceneId);
    }

    std::string payload;
    serializeJson(document, payload);
    payload.push_back('\n');
    return store.setValue(HomepageSceneCurationStoreKey, payload);
}

void SceneManager::sortScenes()
{
    std::sort(scenes_.begin(), scenes_.end(), sceneLess);
}

void SceneManager::normalizeHomepageSceneIds(std::vector<std::string>& sceneIds) const
{
    std::unordered_set<std::string> seen;
    auto iterator = sceneIds.begin();
    while (iterator != sceneIds.end())
    {
        if (!sceneIdExists(*iterator) || !seen.insert(*iterator).second)
        {
            iterator = sceneIds.erase(iterator);
            continue;
        }

        ++iterator;
    }
}

bool SceneManager::sceneIdExists(const std::string_view sceneId) const
{
    for (const SceneDefinitionRecord& scene : scenes_)
    {
        if (scene.id == sceneId)
        {
            return true;
        }
    }

    return false;
}

} // namespace PicoLED