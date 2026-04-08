#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <json.h>

#include "config/ConfigJsonSpecs.h"
#include "kernel/SceneApplicationService.h"
#include "kernel/SceneJsonSpecs.h"

namespace lumalink::http_scene_json
{

struct SceneLibraryListResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<SceneDefinitionRecord> scenes;

    [[nodiscard]] bool operator==(const SceneLibraryListResponse& other) const = default;
};

struct SceneLibraryItemResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    SceneDefinitionRecord scene;

    [[nodiscard]] bool operator==(const SceneLibraryItemResponse& other) const = default;
};

struct SceneMutationResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::string sceneId;

    [[nodiscard]] bool operator==(const SceneMutationResponse& other) const = default;
};

struct SceneBuiltInLookupListResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<SceneBuiltInLookupDefinition> builtInLookups;

    [[nodiscard]] bool operator==(const SceneBuiltInLookupListResponse& other) const = default;
};

struct HomepageSceneCurationRequest
{
    std::vector<std::string> sceneIds;

    [[nodiscard]] bool operator==(const HomepageSceneCurationRequest& other) const = default;
};

struct HomepageSceneCurationResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<std::string> sceneIds;

    [[nodiscard]] bool operator==(const HomepageSceneCurationResponse& other) const = default;
};

using SceneLibraryListResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"scenes", lumalink::json::spec::array_of<SceneDefinitionDocumentSpec>>>;

using SceneLibraryItemResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"scene", SceneDefinitionDocumentSpec>>;

using SceneBuiltInLookupListResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"builtInLookups", lumalink::json::spec::array_of<SceneBuiltInLookupDefinitionSpec>>>;

using SceneApplyAbstractParameterInputSpec =
    lumalink::config_json::NamedValueSpec<SceneAbstractParameterInputValueSpec>;

using SceneApplyRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"sceneId", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"segmentKeys", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"abstractParameters",
                                lumalink::json::spec::array_of<SceneApplyAbstractParameterInputSpec>>>;

using SceneMutationResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"sceneId", lumalink::json::spec::string<>>>;

using HomepageSceneCurationRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"sceneIds", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

using HomepageSceneCurationResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"sceneIds", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

} // namespace lumalink::http_scene_json