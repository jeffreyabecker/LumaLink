#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "config/ConfigJsonSpecs.h"
#include "kernel/SceneApplicationService.h"
#include "kernel/SceneJsonSpecs.h"

namespace lumalink::http_scene_json
{

struct HomepageSceneCurationRequest
{
    std::vector<std::string> sceneIds;

    [[nodiscard]] bool operator==(const HomepageSceneCurationRequest& other) const = default;
};

using SceneLibrarySpec = lumalink::json::spec::array_of<SceneDefinitionDocumentSpec>;

using SceneIdSpec = lumalink::json::spec::string<>;

using SceneBuiltInLookupListSpec = lumalink::json::spec::array_of<SceneBuiltInLookupDefinitionSpec>;

using SceneApplyAbstractParameterInputSpec =
    lumalink::config_json::NamedValueSpec<SceneAbstractParameterInputValueSpec>;

using SceneApplyRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"sceneId", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"segmentKeys", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"abstractParameters",
                                lumalink::json::spec::array_of<SceneApplyAbstractParameterInputSpec>>>;

using HomepageSceneCurationRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"sceneIds", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

using HomepageSceneCurationSpec = lumalink::json::spec::array_of<lumalink::json::spec::string<>>;

} // namespace lumalink::http_scene_json