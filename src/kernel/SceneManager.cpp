#include "kernel/SceneManager.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <string_view>
#include <unordered_set>

#include "kernel/ConfigurationManager.h"
#include "kernel/SceneJsonSpecs.h"
#include "modules/effects_core/firmware/effects/Waveform.h"

namespace lumalink
{

namespace
{

static constexpr std::string_view SceneLibraryRoot = "scenes/library";
static constexpr std::string_view SceneCurationRoot = "scenes/curation";
static constexpr std::string_view HomepageSceneCurationDocumentKey = "scenes/curation/homepage";
static constexpr std::string_view JsonExtension = ".json";
static constexpr std::string_view MessagePackExtension = ".mpk";
static constexpr std::string_view LegacyMessagePackExtension = ".msgpack";

[[nodiscard]] bool endsWith(const std::string_view value, const std::string_view suffix)
{
    return value.size() >= suffix.size() && value.substr(value.size() - suffix.size()) == suffix;
}

[[nodiscard]] std::string stripKnownDocumentExtension(std::string_view key)
{
    if (endsWith(key, JsonExtension))
    {
        return std::string(key.substr(0, key.size() - JsonExtension.size()));
    }

    if (endsWith(key, MessagePackExtension))
    {
        return std::string(key.substr(0, key.size() - MessagePackExtension.size()));
    }

    if (endsWith(key, LegacyMessagePackExtension))
    {
        return std::string(key.substr(0, key.size() - LegacyMessagePackExtension.size()));
    }

    return std::string(key);
}

[[nodiscard]] std::string sceneDocumentKey(std::string_view id)
{
    std::string key(SceneLibraryRoot.begin(), SceneLibraryRoot.end());
    key += '/';
    key.append(id.begin(), id.end());
    return key;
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

void sortSceneDefinitions(std::vector<SceneDefinitionRecord>& scenes)
{
    std::sort(scenes.begin(), scenes.end(), sceneLess);
}

template <typename TDocument, typename TSpec>
[[nodiscard]] std::optional<TDocument> deserializeDocumentModel(const JsonDocument& document)
{
    const auto decoded = lumalink::json::deserialize<TDocument, TSpec>(document.as<JsonVariantConst>());
    if (!decoded.has_value())
    {
        return std::nullopt;
    }

    return *decoded;
}

template <typename TSpec, typename TDocument>
[[nodiscard]] bool serializeDocumentModel(const TDocument& value, JsonDocument& document)
{
    document.clear();
    const auto encoded = lumalink::json::serialize<TSpec>(value, document);
    return encoded.has_value();
}

void normalizeOptionalString(std::optional<std::string>& value)
{
    if (value.has_value() && value->empty())
    {
        value.reset();
    }
}

void normalizeAbstractParameterDescriptor(SceneAbstractParameterDescriptor& descriptor)
{
    normalizeOptionalString(descriptor.builtInType);
    normalizeOptionalString(descriptor.unit);
    normalizeOptionalString(descriptor.icon);
}

void normalizeSceneDefinitionRecord(SceneDefinitionRecord& record)
{
    record.tags.erase(std::remove(record.tags.begin(), record.tags.end(), std::string{}), record.tags.end());

    for (SceneAbstractParameterDescriptor& descriptor : record.abstractParameters)
    {
        normalizeAbstractParameterDescriptor(descriptor);
    }
}

[[nodiscard]] bool validateAbstractParameterDescriptorRecord(const SceneAbstractParameterDescriptor& descriptor)
{
    if (descriptor.id.empty() || descriptor.displayName.empty())
    {
        return false;
    }

    if (descriptor.type == SceneAbstractParameterType::Lookup)
    {
        const bool hasChoices = !descriptor.choices.empty();
        const bool hasBuiltInType = descriptor.builtInType.has_value() && !descriptor.builtInType->empty();
        if (hasChoices == hasBuiltInType || !descriptor.defaultChoice.has_value())
        {
            return false;
        }

        if (hasChoices)
        {
            return *descriptor.defaultChoice < descriptor.choices.size();
        }

        for (const SceneLookupChoice& choice : descriptor.choices)
        {
            if (choice.displayName.empty())
            {
                return false;
            }
        }

        const std::span<const SceneLookupChoice> builtInChoices =
            SceneManager::builtInLookupChoices(*descriptor.builtInType);
        return !builtInChoices.empty() && *descriptor.defaultChoice < builtInChoices.size();
    }

    if (descriptor.defaultChoice.has_value() || !descriptor.choices.empty() || descriptor.builtInType.has_value())
    {
        return false;
    }

    if (descriptor.type == SceneAbstractParameterType::Toggle)
    {
        return descriptor.defaultValue.has_value();
    }

    return descriptor.minValue.has_value() && descriptor.maxValue.has_value() && descriptor.defaultValue.has_value();
}

[[nodiscard]] bool validateStageParameterValue(const SceneStageParameterValue& value)
{
    if (const auto* expression = std::get_if<SceneExpressionValue>(&value))
    {
        return !expression->expression.empty();
    }

    if (const auto* reference = std::get_if<SceneReferenceValue>(&value))
    {
        return !reference->parameterId.empty();
    }

    return true;
}

[[nodiscard]] bool validateStageRecord(const SceneStageRecord& stage)
{
    if (stage.effectId.empty())
    {
        return false;
    }

    std::unordered_set<std::string> parameterIds;
    for (const SceneStageParameter& binding : stage.parameters)
    {
        if (binding.parameterId.empty() || !parameterIds.insert(binding.parameterId).second ||
            !validateStageParameterValue(binding.value))
        {
            return false;
        }
    }

    return true;
}

[[nodiscard]] bool validateSceneDefinitionRecord(const SceneDefinitionRecord& record, const bool requireStages)
{
    if (record.schemaVersion != 1 || record.kind != "scene-definition" || !isValidSceneId(record.id) ||
        record.displayName.empty() || record.version == 0)
    {
        return false;
    }

    if (requireStages && record.stages.empty())
    {
        return false;
    }

    for (const SceneAbstractParameterDescriptor& descriptor : record.abstractParameters)
    {
        if (!validateAbstractParameterDescriptorRecord(descriptor))
        {
            return false;
        }
    }

    uint32_t expectedStageIndex = 0;
    for (const SceneStageRecord& stage : record.stages)
    {
        if (stage.stageIndex != expectedStageIndex || !validateStageRecord(stage))
        {
            return false;
        }

        ++expectedStageIndex;
    }

    return true;
}

} // namespace

SceneManager::SceneManager() = default;

SceneManager::SceneManager(ConfigurationManager& configManager) : configManager_(&configManager)
{
}

SceneManager::~SceneManager() = default;

bool SceneManager::begin()
{
    if (initialized_)
    {
        return true;
    }

    sceneIds_.clear();
    homepageSceneIds_.clear();
    libraryVersion_ = 0;

    if (configManager_ != nullptr)
    {
        if (!loadSceneDocuments() || !loadHomepageCuration())
        {
            return false;
        }
    }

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

std::vector<SceneDefinitionRecord> SceneManager::scenes() const
{
    std::vector<SceneDefinitionRecord> records;
    records.reserve(sceneIds_.size());
    for (const std::string& sceneId : sceneIds_)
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

std::span<const std::string> SceneManager::homepageSceneIds() const
{
    return std::span<const std::string>(homepageSceneIds_.data(), homepageSceneIds_.size());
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

    if (!alreadyIndexed)
    {
        sceneIds_.push_back(scene.id);
        std::sort(sceneIds_.begin(), sceneIds_.end());
    }

    ++libraryVersion_;
    return true;
}

bool SceneManager::removeScene(const std::string_view sceneId)
{
    if (!initialized_ || configManager_ == nullptr)
    {
        return false;
    }

    auto iterator = std::find(sceneIds_.begin(), sceneIds_.end(), std::string(sceneId));
    if (iterator == sceneIds_.end())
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

    if (!configManager_->removeDocumentModel(sceneDocumentKey(sceneId)))
    {
        return false;
    }

    sceneIds_.erase(iterator);
    homepageSceneIds_ = std::move(updatedHomepageIds);
    ++libraryVersion_;
    return true;
}

bool SceneManager::setHomepageSceneIds(std::vector<std::string> sceneIds)
{
    if (!initialized_ || configManager_ == nullptr)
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

bool SceneManager::parseSceneDocument(const JsonDocument& document, SceneDefinitionRecord& record)
{
    const std::optional<SceneDefinitionRecord> decoded =
        deserializeDocumentModel<SceneDefinitionRecord, SceneDefinitionDocumentSpec>(document);
    if (!decoded.has_value())
    {
        return false;
    }

    SceneDefinitionRecord normalized = *decoded;
    normalizeSceneDefinitionRecord(normalized);
    if (!validateSceneDefinitionRecord(normalized, false))
    {
        return false;
    }

    record = std::move(normalized);
    return true;
}

bool SceneManager::serializeSceneDocument(const SceneDefinitionRecord& record, JsonDocument& document)
{
    SceneDefinitionRecord normalized = record;
    normalizeSceneDefinitionRecord(normalized);
    if (!validateSceneDefinitionRecord(normalized, true))
    {
        return false;
    }

    return serializeDocumentModel<SceneDefinitionDocumentSpec>(normalized, document);
}

bool SceneManager::validateSceneId(const std::string_view sceneId)
{
    return isValidSceneId(sceneId);
}

bool SceneManager::loadSceneDocuments()
{
    if (configManager_ == nullptr)
    {
        return true;
    }

    const std::vector<std::string> keys = configManager_->listDocuments(SceneLibraryRoot);
    for (const std::string& key : keys)
    {
        const std::optional<SceneDefinitionRecord> record =
            configManager_->readDocumentModel<SceneDefinitionRecord, SceneDefinitionDocumentSpec>(sceneDocumentKey(key));
        if (!record.has_value())
        {
            continue;
        }

        const std::string listedSceneId = stripKnownDocumentExtension(key);
        if (listedSceneId != record->id || sceneIdExists(record->id))
        {
            continue;
        }

        sceneIds_.push_back(record->id);
    }

    std::sort(sceneIds_.begin(), sceneIds_.end());
    return true;
}

std::optional<SceneDefinitionRecord> SceneManager::loadSceneDocument(const std::string_view sceneId) const
{
    if (configManager_ == nullptr || sceneId.empty())
    {
        return std::nullopt;
    }

    const std::optional<SceneDefinitionRecord> record =
        configManager_->readDocumentModel<SceneDefinitionRecord, SceneDefinitionDocumentSpec>(sceneDocumentKey(sceneId));
    if (!record.has_value() || record->id != sceneId)
    {
        return std::nullopt;
    }

    return record;
}

bool SceneManager::loadHomepageCuration()
{
    if (configManager_ == nullptr)
    {
        return true;
    }

    const std::optional<HomepageSceneCurationDocument> homepageDocument =
        configManager_->readDocumentModel<HomepageSceneCurationDocument, HomepageSceneCurationDocumentSpec>(
            HomepageSceneCurationDocumentKey);
    if (!homepageDocument.has_value())
    {
        homepageSceneIds_.clear();
        return true;
    }

    homepageSceneIds_ = homepageDocument->sceneIds;

    normalizeHomepageSceneIds(homepageSceneIds_);
    return true;
}

bool SceneManager::writeSceneDocument(const SceneDefinitionRecord& record) const
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    return configManager_->writeDocumentModel<SceneDefinitionRecord, SceneDefinitionDocumentSpec>(
        sceneDocumentKey(record.id), record);
}

bool SceneManager::writeHomepageCurationDocument(const std::vector<std::string>& sceneIds) const
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    const HomepageSceneCurationDocument homepageDocument{1, "scene-homepage-curation", sceneIds};
    return configManager_->writeDocumentModel<HomepageSceneCurationDocument, HomepageSceneCurationDocumentSpec>(
        HomepageSceneCurationDocumentKey, homepageDocument);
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
    for (const std::string& scene : sceneIds_)
    {
        if (scene == sceneId)
        {
            return true;
        }
    }

    return false;
}

} // namespace lumalink