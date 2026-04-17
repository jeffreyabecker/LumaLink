#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "ConfigurationManager.h"
#include "modules/effects_core/firmware/scenes/SceneTypes.h"

namespace lumalink
{

class SceneManager
{
  public:
    SceneManager();
    explicit SceneManager(ConfigurationManager& configManager);
    ~SceneManager();

    std::vector<SceneDefinitionRecord> scenes() const;
    std::optional<SceneDefinitionRecord> findScene(std::string_view sceneId) const;
    std::vector<std::string> homepageSceneIds() const;
    static std::span<const SceneBuiltInLookupDefinition> builtInLookups();
    static std::span<const SceneLookupChoice> builtInLookupChoices(std::string_view builtInType);
    bool upsertScene(SceneDefinitionRecord scene);
    bool removeScene(std::string_view sceneId);
    bool setHomepageSceneIds(std::vector<std::string> sceneIds);

  private:
    std::vector<std::string> loadSceneDocuments() const;
    std::optional<SceneDefinitionRecord> loadSceneDocument(std::string_view sceneId) const;
    std::vector<std::string> loadHomepageCuration() const;
    bool writeSceneDocument(const SceneDefinitionRecord& record) const;
    bool writeHomepageCurationDocument(const std::vector<std::string>& sceneIds) const;
    void normalizeHomepageSceneIds(std::vector<std::string>& sceneIds) const;
    bool sceneIdExists(std::string_view sceneId) const;

    ConfigurationManager* configManager_ = nullptr;
};

} // namespace lumalink
