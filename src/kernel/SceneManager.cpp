#include "kernel/SceneManager.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <limits>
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

[[nodiscard]] const char* sceneAbstractParameterTypeName(const SceneAbstractParameterType type)
{
    switch (type)
    {
        case SceneAbstractParameterType::Slider:
            return "Slider";
        case SceneAbstractParameterType::Toggle:
            return "Toggle";
        case SceneAbstractParameterType::Select:
            return "Select";
        case SceneAbstractParameterType::Lookup:
            return "Lookup";
    }

    return "Slider";
}

[[nodiscard]] bool parseSceneAbstractParameterType(const std::string_view type, SceneAbstractParameterType& parsedType)
{
    if (type == "Slider")
    {
        parsedType = SceneAbstractParameterType::Slider;
        return true;
    }

    if (type == "Toggle")
    {
        parsedType = SceneAbstractParameterType::Toggle;
        return true;
    }

    if (type == "Select")
    {
        parsedType = SceneAbstractParameterType::Select;
        return true;
    }

    if (type == "Lookup")
    {
        parsedType = SceneAbstractParameterType::Lookup;
        return true;
    }

    return false;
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

[[nodiscard]] bool parseLookupChoiceValue(const JsonVariantConst valueJson, SceneLookupChoiceValue& value)
{
    if (valueJson.is<const char*>())
    {
        value = std::string(valueJson | "");
        return true;
    }

    if (valueJson.is<int>() || valueJson.is<long>() || valueJson.is<int32_t>())
    {
        value = static_cast<int32_t>(valueJson | 0);
        return true;
    }

    if (valueJson.is<float>() || valueJson.is<double>())
    {
        value = valueJson | 0.0;
        return true;
    }

    return false;
}

void writeLookupChoiceValue(JsonObject choiceJson, const SceneLookupChoiceValue& value)
{
    if (std::holds_alternative<int32_t>(value))
    {
        choiceJson["value"] = std::get<int32_t>(value);
        return;
    }

    if (std::holds_alternative<double>(value))
    {
        choiceJson["value"] = std::get<double>(value);
        return;
    }

    choiceJson["value"] = std::get<std::string>(value);
}

[[nodiscard]] bool parseStageParameterValue(const JsonVariantConst valueJson, SceneStageParameterValue& value)
{
    if (valueJson.is<JsonObjectConst>())
    {
        JsonObjectConst object = valueJson.as<JsonObjectConst>();
        if (object.size() != 1)
        {
            return false;
        }

        if (object["expr"].is<const char*>())
        {
            const std::string expression = object["expr"] | "";
            if (expression.empty())
            {
                return false;
            }

            value = SceneExpressionValue{expression};
            return true;
        }

        if (object["ref"].is<const char*>())
        {
            const std::string parameterId = object["ref"] | "";
            if (parameterId.empty())
            {
                return false;
            }

            value = SceneReferenceValue{parameterId};
            return true;
        }

        return false;
    }

    if (valueJson.is<bool>())
    {
        value = SceneScalarValue{valueJson | false};
        return true;
    }

    if (valueJson.is<const char*>())
    {
        value = SceneScalarValue{std::string(valueJson | "")};
        return true;
    }

    if (valueJson.is<int>() || valueJson.is<long>() || valueJson.is<int32_t>())
    {
        value = SceneScalarValue{static_cast<int32_t>(valueJson | 0)};
        return true;
    }

    if (valueJson.is<float>() || valueJson.is<double>())
    {
        value = SceneScalarValue{valueJson | 0.0};
        return true;
    }

    return false;
}

void writeStageParameterValue(JsonObject parametersJson, const std::string& parameterId,
                              const SceneStageParameterValue& value)
{
    if (std::holds_alternative<SceneScalarValue>(value))
    {
        const SceneScalarValue& scalar = std::get<SceneScalarValue>(value);
        if (std::holds_alternative<int32_t>(scalar))
        {
            parametersJson[parameterId] = std::get<int32_t>(scalar);
            return;
        }

        if (std::holds_alternative<double>(scalar))
        {
            parametersJson[parameterId] = std::get<double>(scalar);
            return;
        }

        if (std::holds_alternative<bool>(scalar))
        {
            parametersJson[parameterId] = std::get<bool>(scalar);
            return;
        }

        parametersJson[parameterId] = std::get<std::string>(scalar);
        return;
    }

    if (std::holds_alternative<SceneExpressionValue>(value))
    {
        JsonObject expressionJson = parametersJson[parameterId].to<JsonObject>();
        expressionJson["expr"] = std::get<SceneExpressionValue>(value).expression;
        return;
    }

    JsonObject referenceJson = parametersJson[parameterId].to<JsonObject>();
    referenceJson["ref"] = std::get<SceneReferenceValue>(value).parameterId;
}

[[nodiscard]] bool parseAbstractParameterDescriptor(const JsonObjectConst parameter,
                                                    SceneAbstractParameterDescriptor& descriptor)
{
    const char* parameterId = parameter["id"] | "";
    const char* parameterDisplayName = parameter["displayName"] | "";
    const char* parameterTypeName = parameter["type"] | "";
    if (parameterId[0] == '\0' || parameterDisplayName[0] == '\0' || parameterTypeName[0] == '\0')
    {
        return false;
    }

    SceneAbstractParameterType parsedType;
    if (!parseSceneAbstractParameterType(parameterTypeName, parsedType))
    {
        return false;
    }

    descriptor = SceneAbstractParameterDescriptor{};
    descriptor.id = parameterId;
    descriptor.displayName = parameterDisplayName;
    descriptor.type = parsedType;

    if (!parameter["minValue"].isNull())
    {
        descriptor.minValue = static_cast<int32_t>(parameter["minValue"] | 0);
    }

    if (!parameter["maxValue"].isNull())
    {
        descriptor.maxValue = static_cast<int32_t>(parameter["maxValue"] | 0);
    }

    if (!parameter["defaultValue"].isNull())
    {
        descriptor.defaultValue = static_cast<int32_t>(parameter["defaultValue"] | 0);
    }

    if (!parameter["defaultChoice"].isNull())
    {
        descriptor.defaultChoice = parameter["defaultChoice"] | 0U;
    }

    if (parameter["builtInType"].is<const char*>())
    {
        const std::string builtInType = parameter["builtInType"] | "";
        if (!builtInType.empty())
        {
            descriptor.builtInType = builtInType;
        }
    }

    if (parameter["unit"].is<const char*>())
    {
        const std::string unit = parameter["unit"] | "";
        if (!unit.empty())
        {
            descriptor.unit = unit;
        }
    }

    if (parameter["icon"].is<const char*>())
    {
        const std::string icon = parameter["icon"] | "";
        if (!icon.empty())
        {
            descriptor.icon = icon;
        }
    }

    JsonArrayConst choices = parameter["choices"].as<JsonArrayConst>();
    for (JsonVariantConst choiceVariant : choices)
    {
        JsonObjectConst choiceObject = choiceVariant.as<JsonObjectConst>();
        if (choiceObject.isNull())
        {
            return false;
        }

        const char* choiceDisplayName = choiceObject["displayName"] | "";
        if (choiceDisplayName[0] == '\0')
        {
            return false;
        }

        SceneLookupChoice choice;
        choice.displayName = choiceDisplayName;
        if (!parseLookupChoiceValue(choiceObject["value"], choice.value))
        {
            return false;
        }

        descriptor.choices.push_back(std::move(choice));
    }

    if (descriptor.type == SceneAbstractParameterType::Lookup)
    {
        const bool hasChoices = !descriptor.choices.empty();
        const bool hasBuiltInType = descriptor.builtInType.has_value() && !descriptor.builtInType->empty();
        if (hasChoices == hasBuiltInType || !descriptor.defaultChoice.has_value())
        {
            return false;
        }

        if (hasChoices && *descriptor.defaultChoice >= descriptor.choices.size())
        {
            return false;
        }

        if (hasBuiltInType)
        {
            const std::span<const SceneLookupChoice> builtInChoices =
                SceneManager::builtInLookupChoices(*descriptor.builtInType);
            if (builtInChoices.empty() || *descriptor.defaultChoice >= builtInChoices.size())
            {
                return false;
            }
        }

        return true;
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

void writeAbstractParameterDescriptor(JsonObject json, const SceneAbstractParameterDescriptor& descriptor)
{
    json["id"] = descriptor.id;
    json["displayName"] = descriptor.displayName;
    json["type"] = sceneAbstractParameterTypeName(descriptor.type);

    if (descriptor.minValue.has_value())
    {
        json["minValue"] = *descriptor.minValue;
    }

    if (descriptor.maxValue.has_value())
    {
        json["maxValue"] = *descriptor.maxValue;
    }

    if (descriptor.defaultValue.has_value())
    {
        json["defaultValue"] = *descriptor.defaultValue;
    }

    if (descriptor.defaultChoice.has_value())
    {
        json["defaultChoice"] = *descriptor.defaultChoice;
    }

    if (descriptor.builtInType.has_value())
    {
        json["builtInType"] = *descriptor.builtInType;
    }

    if (descriptor.unit.has_value())
    {
        json["unit"] = *descriptor.unit;
    }

    if (descriptor.icon.has_value())
    {
        json["icon"] = *descriptor.icon;
    }

    if (!descriptor.choices.empty())
    {
        JsonArray choices = json["choices"].to<JsonArray>();
        for (const SceneLookupChoice& choice : descriptor.choices)
        {
            JsonObject choiceJson = choices.add<JsonObject>();
            choiceJson["displayName"] = choice.displayName;
            writeLookupChoiceValue(choiceJson, choice.value);
        }
    }
}

[[nodiscard]] bool parseStageRecord(const JsonObjectConst stage, SceneStageRecord& stageRecord)
{
    const uint32_t stageIndex = stage["stageIndex"] | static_cast<uint32_t>(std::numeric_limits<uint32_t>::max());
    const char* effectId = stage["effectId"] | "";
    JsonObjectConst parameters = stage["parameters"].as<JsonObjectConst>();
    if (stageIndex == std::numeric_limits<uint32_t>::max() || effectId[0] == '\0' || parameters.isNull())
    {
        return false;
    }

    stageRecord = SceneStageRecord{};
    stageRecord.stageIndex = stageIndex;
    stageRecord.effectId = effectId;
    for (JsonPairConst parameter : parameters)
    {
        const char* parameterId = parameter.key().c_str();
        if (parameterId == nullptr || parameterId[0] == '\0')
        {
            return false;
        }

        SceneStageParameter binding;
        binding.parameterId = parameterId;
        if (!parseStageParameterValue(parameter.value(), binding.value))
        {
            return false;
        }

        stageRecord.parameters.push_back(std::move(binding));
    }

    return true;
}

void writeStageRecord(JsonObject json, const SceneStageRecord& stage)
{
    json["stageIndex"] = stage.stageIndex;
    json["effectId"] = stage.effectId;
    JsonObject parameters = json["parameters"].to<JsonObject>();
    for (const SceneStageParameter& binding : stage.parameters)
    {
        writeStageParameterValue(parameters, binding.parameterId, binding.value);
    }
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

    if (!configManager_->removeDocument(sceneDocumentKey(sceneId)))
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
    JsonObjectConst root = document.as<JsonObjectConst>();
    if (root.isNull() || (root["schemaVersion"] | 0) != 1)
    {
        return false;
    }

    const char* kind = root["kind"] | "";
    const char* id = root["id"] | "";
    const char* displayName = root["displayName"] | "";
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

    record = SceneDefinitionRecord{};
    record.id = id;
    record.displayName = displayName;
    record.description = std::string(root["description"] | "");
    record.version = version;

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

    for (JsonVariantConst parameterVariant : abstractParameters)
    {
        JsonObjectConst parameter = parameterVariant.as<JsonObjectConst>();
        if (parameter.isNull())
        {
            return false;
        }

        SceneAbstractParameterDescriptor descriptor;
        if (!parseAbstractParameterDescriptor(parameter, descriptor))
        {
            return false;
        }

        record.abstractParameters.push_back(std::move(descriptor));
    }

    uint32_t expectedStageIndex = 0;
    for (JsonVariantConst stageVariant : stages)
    {
        JsonObjectConst stage = stageVariant.as<JsonObjectConst>();
        if (stage.isNull())
        {
            return false;
        }

        SceneStageRecord stageRecord;
        if (!parseStageRecord(stage, stageRecord) || stageRecord.stageIndex != expectedStageIndex)
        {
            return false;
        }

        record.stages.push_back(std::move(stageRecord));
        ++expectedStageIndex;
    }

    return true;
}

bool SceneManager::serializeSceneDocument(const SceneDefinitionRecord& record, JsonDocument& document)
{
    if (!validateSceneId(record.id) || record.displayName.empty() || record.version == 0 || record.stages.empty())
    {
        return false;
    }

    document.clear();
    JsonObject root = document.to<JsonObject>();
    root["schemaVersion"] = 1;
    root["kind"] = "scene-definition";
    root["id"] = record.id;
    root["displayName"] = record.displayName;
    root["description"] = record.description;
    root["version"] = record.version;

    JsonArray tags = root["tags"].to<JsonArray>();
    for (const std::string& tag : record.tags)
    {
        tags.add(tag);
    }

    JsonArray abstractParameters = root["abstractParameters"].to<JsonArray>();
    for (const SceneAbstractParameterDescriptor& descriptor : record.abstractParameters)
    {
        if (!validateAbstractParameterDescriptorRecord(descriptor))
        {
            return false;
        }

        JsonObject parameterJson = abstractParameters.add<JsonObject>();
        writeAbstractParameterDescriptor(parameterJson, descriptor);
    }

    JsonArray stages = root["stages"].to<JsonArray>();
    uint32_t expectedStageIndex = 0;
    for (const SceneStageRecord& stage : record.stages)
    {
        if (stage.stageIndex != expectedStageIndex || stage.effectId.empty())
        {
            return false;
        }

        JsonObject stageJson = stages.add<JsonObject>();
        writeStageRecord(stageJson, stage);
        ++expectedStageIndex;
    }

    return true;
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
        const ConfigDocument doc = configManager_->readDocument(sceneDocumentKey(key));
        if (!doc.exists)
        {
            continue;
        }

        JsonDocument document;
        if (deserializeJson(document, doc.content.data(), doc.content.size()) != DeserializationError::Ok)
        {
            continue;
        }

        SceneDefinitionRecord record;
        if (!parseSceneDocument(document, record))
        {
            continue;
        }

        if (std::string_view(key) != record.id || sceneIdExists(record.id))
        {
            continue;
        }

        sceneIds_.push_back(record.id);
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

    const ConfigDocument doc = configManager_->readDocument(sceneDocumentKey(sceneId));
    if (!doc.exists)
    {
        return std::nullopt;
    }

    JsonDocument document;
    if (deserializeJson(document, doc.content.data(), doc.content.size()) != DeserializationError::Ok)
    {
        return std::nullopt;
    }

    SceneDefinitionRecord record;
    if (!parseSceneDocument(document, record) || record.id != sceneId)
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

    const ConfigDocument doc = configManager_->readDocument(HomepageSceneCurationDocumentKey);
    if (!doc.exists)
    {
        homepageSceneIds_.clear();
        return true;
    }

    JsonDocument document;
    if (deserializeJson(document, doc.content.data(), doc.content.size()) != DeserializationError::Ok)
    {
        return true;
    }

    const std::optional<HomepageSceneCurationDocument> homepageDocument =
        deserializeDocumentModel<HomepageSceneCurationDocument, HomepageSceneCurationDocumentSpec>(document);
    if (!homepageDocument.has_value())
    {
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

    JsonDocument document;
    if (!serializeSceneDocument(record, document))
    {
        return false;
    }

    std::string payload;
    serializeJson(document, payload);
    payload.push_back('\n');
    const auto* bytes = reinterpret_cast<const uint8_t*>(payload.data());
    return configManager_->writeDocument(sceneDocumentKey(record.id), std::span<const uint8_t>(bytes, payload.size()));
}

bool SceneManager::writeHomepageCurationDocument(const std::vector<std::string>& sceneIds) const
{
    if (configManager_ == nullptr)
    {
        return false;
    }

    JsonDocument document;
    const HomepageSceneCurationDocument homepageDocument{1, "scene-homepage-curation", sceneIds};
    if (!serializeDocumentModel<HomepageSceneCurationDocumentSpec>(homepageDocument, document))
    {
        return false;
    }

    std::string payload;
    serializeJson(document, payload);
    payload.push_back('\n');
    const auto* bytes = reinterpret_cast<const uint8_t*>(payload.data());
    return configManager_->writeDocument(HomepageSceneCurationDocumentKey,
                                         std::span<const uint8_t>(bytes, payload.size()));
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