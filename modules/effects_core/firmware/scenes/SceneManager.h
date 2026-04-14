#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "ConfigurationManager.h"

namespace lumalink
{

enum class SceneAbstractParameterType : uint8_t
{
    Slider,
    Toggle,
    Select,
    Lookup,
};

using SceneLookupChoiceValue = std::variant<int32_t, double, std::string>;

struct SceneLookupChoice
{
    std::string displayName;
    SceneLookupChoiceValue value;

     bool operator==(const SceneLookupChoice& other) const = default;
};

struct SceneBuiltInLookupDefinition
{
    std::string builtInType;
    std::vector<SceneLookupChoice> choices;

     bool operator==(const SceneBuiltInLookupDefinition& other) const = default;
};

struct SceneAbstractParameterDescriptor
{
    std::string id;
    std::string displayName;
    SceneAbstractParameterType type = SceneAbstractParameterType::Slider;
    std::optional<int32_t> minValue;
    std::optional<int32_t> maxValue;
    std::optional<int32_t> defaultValue;
    std::vector<SceneLookupChoice> choices;
    std::optional<uint32_t> defaultChoice;
    std::optional<std::string> builtInType;
    std::optional<std::string> unit;
    std::optional<std::string> icon;

     bool operator==(const SceneAbstractParameterDescriptor& other) const = default;
};

using SceneScalarValue = std::variant<int32_t, double, bool, std::string>;

struct SceneExpressionValue
{
    std::string expression;

     bool operator==(const SceneExpressionValue& other) const = default;
};

struct SceneReferenceValue
{
    std::string parameterId;

     bool operator==(const SceneReferenceValue& other) const = default;
};

using SceneStageParameterValue = std::variant<SceneScalarValue, SceneExpressionValue, SceneReferenceValue>;

struct SceneStageParameter
{
    std::string parameterId;
    SceneStageParameterValue value;

     bool operator==(const SceneStageParameter& other) const = default;
};

struct SceneStageRecord
{
    uint32_t stageIndex = 0;
    std::string effectId;
    std::vector<SceneStageParameter> parameters;

     bool operator==(const SceneStageRecord& other) const = default;
};

struct SceneDefinitionRecord
{
    std::string kind = "scene-definition";
    std::string id;
    std::string displayName;
    std::string description;
    std::vector<std::string> tags;
    std::vector<SceneAbstractParameterDescriptor> abstractParameters;
    std::vector<SceneStageRecord> stages;

     bool operator==(const SceneDefinitionRecord& other) const = default;
};

struct HomepageSceneCurationDocument
{
    std::string kind = "scene-homepage-curation";
    std::vector<std::string> sceneIds;

     bool operator==(const HomepageSceneCurationDocument& other) const = default;
};

using HomepageSceneCurationDocumentSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"kind", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"sceneIds",
                                                             lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

class SceneManager
{
  public:
    SceneManager();
    explicit SceneManager(ConfigurationManager& configManager);
    ~SceneManager();

    bool begin();
     bool ready() const;
     std::vector<SceneDefinitionRecord> scenes() const;
     std::optional<SceneDefinitionRecord> findScene(std::string_view sceneId) const;
     std::vector<std::string> homepageSceneIds() const;
     static std::span<const SceneBuiltInLookupDefinition> builtInLookups();
     static std::span<const SceneLookupChoice> builtInLookupChoices(std::string_view builtInType);
     static bool parseSceneDocument(const JsonDocument& document, SceneDefinitionRecord& record);
     static bool serializeSceneDocument(const SceneDefinitionRecord& record, JsonDocument& document);
    bool upsertScene(SceneDefinitionRecord scene);
    bool removeScene(std::string_view sceneId);
    bool setHomepageSceneIds(std::vector<std::string> sceneIds);

  private:
        static bool validateSceneId(std::string_view sceneId);
        std::vector<std::string> loadSceneDocuments() const;
        std::optional<SceneDefinitionRecord> loadSceneDocument(std::string_view sceneId) const;
        std::vector<std::string> loadHomepageCuration() const;
        bool writeSceneDocument(const SceneDefinitionRecord& record) const;
        bool writeHomepageCurationDocument(const std::vector<std::string>& sceneIds) const;
    void normalizeHomepageSceneIds(std::vector<std::string>& sceneIds) const;
        bool sceneIdExists(std::string_view sceneId) const;

    ConfigurationManager* configManager_ = nullptr;
    bool initialized_ = false;
};

} // namespace lumalink

template <> struct lumalink::json::traits::object_fields<lumalink::HomepageSceneCurationDocument>
{
    static constexpr auto members = std::make_tuple(&lumalink::HomepageSceneCurationDocument::kind,
                                                    &lumalink::HomepageSceneCurationDocument::sceneIds);
};