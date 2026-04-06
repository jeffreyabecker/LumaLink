#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "platform/IFileSystem.h"

namespace PicoLED
{

struct SceneDefinitionRecord
{
    std::string id;
    std::string displayName;
    std::string description;
    std::vector<std::string> tags;
    uint32_t version = 0;
    std::string documentJson;

    [[nodiscard]] bool operator==(const SceneDefinitionRecord& other) const = default;
};

class SceneManager
{
  public:
    SceneManager();
    explicit SceneManager(IFileSystem& filesystem);
    ~SceneManager();

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] uint64_t libraryVersion() const;
    [[nodiscard]] std::span<const SceneDefinitionRecord> scenes() const;
    [[nodiscard]] const SceneDefinitionRecord* findScene(std::string_view sceneId) const;
    [[nodiscard]] std::span<const std::string> homepageSceneIds() const;
    bool upsertSceneDocument(std::string documentJson);
    bool removeScene(std::string_view sceneId);
    bool setHomepageSceneIds(std::vector<std::string> sceneIds);

  private:
    [[nodiscard]] static bool parseSceneDocument(std::string_view documentJson, SceneDefinitionRecord& record);
    [[nodiscard]] static bool validateSceneId(std::string_view sceneId);
    [[nodiscard]] bool loadSceneDocuments();
    [[nodiscard]] bool loadHomepageCuration();
    [[nodiscard]] bool writeSceneDocument(const SceneDefinitionRecord& record) const;
    [[nodiscard]] bool writeHomepageCurationDocument(const std::vector<std::string>& sceneIds) const;
    void sortScenes();
    void normalizeHomepageSceneIds(std::vector<std::string>& sceneIds) const;
    [[nodiscard]] bool sceneIdExists(std::string_view sceneId) const;

    IFileSystem* filesystem_ = nullptr;
    std::vector<SceneDefinitionRecord> scenes_{};
    std::vector<std::string> homepageSceneIds_{};
    uint64_t libraryVersion_ = 0;
    bool initialized_ = false;
};

} // namespace PicoLED