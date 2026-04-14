#include "SceneManager.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <string_view>
#include <unordered_set>

#include "ConfigurationManager.h"
#include "modules/effects_core/firmware/scenes/SceneJsonSpecs.h"
#include "modules/effects_core/firmware/effects/Waveform.h"

namespace lumalink
{

namespace
{

static constexpr std::string_view SceneLibraryRoot = "scenes/library";
static constexpr std::string_view HomepageSceneCurationDocumentKey = "scenes/curation/homepage";

 std::string sceneDocumentKey(std::string_view id)
{
    std::string key(SceneLibraryRoot.begin(), SceneLibraryRoot.end());
    key += '/';
    key.append(id.begin(), id.end());
    return key;
}

TypedConfigManager<SceneDefinitionRecord, SceneDefinitionDocumentSpec>
sceneDocumentManager(ConfigurationManager& configurationManager)
{
    return TypedConfigManager<SceneDefinitionRecord, SceneDefinitionDocumentSpec>(configurationManager);
}

TypedConfigManager<HomepageSceneCurationDocument, HomepageSceneCurationDocumentSpec>
homepageCurationManager(ConfigurationManager& configurationManager)
{
    return TypedConfigManager<HomepageSceneCurationDocument, HomepageSceneCurationDocumentSpec>(configurationManager);
}

const std::array<SceneLookupChoice, 5>& waveformLookupChoices()
{
    static const std::array<SceneLookupChoice, 5> choices = {
        SceneLookupChoice{"Sine", std::string(render::effects_helper::WaveformSine)},
        SceneLookupChoice{"Triangle", std::string(render::effects_helper::WaveformTriangle)},
        SceneLookupChoice{"Saw", std::string(render::effects_helper::WaveformSaw)},
        SceneLookupChoice{"Pulse", std::string(render::effects_helper::WaveformPulse)},
        SceneLookupChoice{"Eased Breathe", std::string(render::effects_helper::WaveformEasedBreathe)},
    };

    return choices;
}

const std::array<SceneBuiltInLookupDefinition, 1>& builtInLookupDefinitions()
{
    static const std::array<SceneBuiltInLookupDefinition, 1> definitions = {
        SceneBuiltInLookupDefinition{
            "waveform", std::vector<SceneLookupChoice>(waveformLookupChoices().begin(), waveformLookupChoices().end())},
    };

    return definitions;
}

 bool isSceneIdSeparator(const char value)
{
    return value == '-' || value == '.' || value == '_';
}

 bool isValidSceneId(const std::string_view id)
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

 bool sceneLess(const SceneDefinitionRecord& left, const SceneDefinitionRecord& right)
{
    if (left.displayName != right.displayName)
    {
        return left.displayName < right.displayName;
    }

    return left.id < right.id;
}

void sortSceneDefinitions(std::vector<SceneDefinitionRecord>& scenes)
{
    std::sort(scenes.begin(), scenes.end(), sceneLess);
}

} // namespace

SceneManager::SceneManager() = default;

SceneManager::SceneManager(ConfigurationManager& configManager)
    : configManager_(&configManager)
{
}

SceneManager::~SceneManager() = default;

bool SceneManager::begin()
{
    if (initialized_)
    {
        return true;
    }

    initialized_ = true;
    return true;
}

bool SceneManager::ready() const
{
    return initialized_;
}

std::vector<SceneDefinitionRecord> SceneManager::scenes() const
{
    const std::vector<std::string> sceneIds = loadSceneDocuments();
    std::vector<SceneDefinitionRecord> records;
    records.reserve(sceneIds.size());
    for (const std::string& sceneId : sceneIds)
    {
        const std::optional<SceneDefinitionRecord> record = loadSceneDocument(sceneId);
        if (!record.has_value())
        {
            continue;
        }

        records.push_back(*record);
    }

    sortSceneDefinitions(records);
    return records;
}

std::optional<SceneDefinitionRecord> SceneManager::findScene(const std::string_view sceneId) const
{
    return loadSceneDocument(sceneId);
}

std::vector<std::string> SceneManager::homepageSceneIds() const
{
    return loadHomepageCuration();
}

std::span<const SceneBuiltInLookupDefinition> SceneManager::builtInLookups()
{
    const auto& definitions = builtInLookupDefinitions();
    return std::span<const SceneBuiltInLookupDefinition>(definitions.data(), definitions.size());
}

std::span<const SceneLookupChoice> SceneManager::builtInLookupChoices(const std::string_view builtInType)
{
    const auto& definitions = builtInLookupDefinitions();
    const auto iterator = std::find_if(definitions.begin(), definitions.end(),
                                       [builtInType](const SceneBuiltInLookupDefinition& definition)
                                       { return definition.builtInType == builtInType; });
    if (iterator == definitions.end())
    {
        return {};
    }

    return iterator->choices;
}

bool SceneManager::upsertScene(SceneDefinitionRecord scene)
{
    if (!initialized_ || configManager_ == nullptr)
    {
        return false;
    }

    const bool alreadyIndexed = sceneIdExists(scene.id);
    const std::optional<SceneDefinitionRecord> existing = alreadyIndexed ? loadSceneDocument(scene.id) : std::nullopt;
    if (existing.has_value() && *existing == scene)
    {
        return true;
    }

    if (!writeSceneDocument(scene))
    {
        return false;
    }

    return true;
}

bool SceneManager::removeScene(const std::string_view sceneId)
{
    if (!initialized_ || configManager_ == nullptr)
    {
        return false;
    }

    if (!loadSceneDocument(sceneId).has_value())
    {
        return true;
    }

    const std::vector<std::string> currentHomepageIds = loadHomepageCuration();
    std::vector<std::string> updatedHomepageIds = currentHomepageIds;
    updatedHomepageIds.erase(std::remove(updatedHomepageIds.begin(), updatedHomepageIds.end(), std::string(sceneId)),
                             updatedHomepageIds.end());
    if (updatedHomepageIds != currentHomepageIds && !writeHomepageCurationDocument(updatedHomepageIds))
    {
        return false;
    }

    if (!sceneDocumentManager(*configManager_).remove(sceneDocumentKey(sceneId)))
    {
        return false;
    }
    return true;
}

bool SceneManager::setHomepageSceneIds(std::vector<std::string> sceneIds)
{
    if (!initialized_ || configManager_ == nullptr)
    {
        return false;
    }

    normalizeHomepageSceneIds(sceneIds);
    if (loadHomepageCuration() == sceneIds)
    {
        return true;
    }

    if (!writeHomepageCurationDocument(sceneIds))
    {
        return false;
    }
    return true;
}

bool SceneManager::validateSceneId(const std::string_view sceneId)
{
    return isValidSceneId(sceneId);
}

std::vector<std::string> SceneManager::loadSceneDocuments() const
{
    std::vector<std::string> sceneIds;
    if (configManager_ == nullptr)
    {
        return sceneIds;
    }

    const std::vector<std::string> keys = sceneDocumentManager(*configManager_).listDocuments(SceneLibraryRoot);
    sceneIds.reserve(keys.size());
    for (const std::string& key : keys)
    {
        const std::optional<SceneDefinitionRecord> record = loadSceneDocument(key);
        if (!record.has_value())
        {
            continue;
        }

        if (std::find(sceneIds.begin(), sceneIds.end(), record->id) != sceneIds.end())
        {
            continue;
        }

        sceneIds.push_back(record->id);
    }

    std::sort(sceneIds.begin(), sceneIds.end());
    return sceneIds;
}

std::optional<SceneDefinitionRecord> SceneManager::loadSceneDocument(const std::string_view sceneId) const
{
    if (configManager_ == nullptr || sceneId.empty())
    {
        return std::nullopt;
    }

    const std::optional<SceneDefinitionRecord> record = sceneDocumentManager(*configManager_).read(sceneDocumentKey(sceneId));
    if (!record.has_value() || record->id != sceneId)
    {
        return std::nullopt;
    }

    return record;
}

std::vector<std::string> SceneManager::loadHomepageCuration() const
{
    std::vector<std::string> sceneIds;
    if (configManager_ == nullptr)
    {
        return sceneIds;
    }

    const std::optional<HomepageSceneCurationDocument> homepageDocument =
        homepageCurationManager(*configManager_).read(HomepageSceneCurationDocumentKey);
    if (!homepageDocument.has_value())
    {
        return sceneIds;
    }

    sceneIds = homepageDocument->sceneIds;
    normalizeHomepageSceneIds(sceneIds);
    return sceneIds;
}

bool SceneManager::writeSceneDocument(const SceneDefinitionRecord& record) const
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    return sceneDocumentManager(*configManager_).write(sceneDocumentKey(record.id), record);
}

bool SceneManager::writeHomepageCurationDocument(const std::vector<std::string>& sceneIds) const
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    const HomepageSceneCurationDocument homepageDocument{"scene-homepage-curation", sceneIds};
    return homepageCurationManager(*configManager_).write(HomepageSceneCurationDocumentKey, homepageDocument);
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
    return loadSceneDocument(sceneId).has_value();
}

} // namespace lumalink