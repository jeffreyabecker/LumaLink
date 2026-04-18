#pragma once

#include <LumaLinkHttp.h>

#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "modules/effects_core/firmware/scenes/SceneApplicationService.h"
#include "modules/effects_core/firmware/scenes/SceneJsonSpecs.h"
#include "modules/effects_core/firmware/scenes/SceneManager.h"
#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/OpenApiBuilder.h"

namespace lumalink::module::http
{

struct HomepageSceneCurationRequest
{
    std::vector<std::string> sceneIds;

    bool operator==(const HomepageSceneCurationRequest& other) const = default;
};

using HomepageSceneCurationRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"sceneIds", lumalink::json::spec::array_of<lumalink::IdSpec>>>;

class SceneController
{
  public:
    SceneController(SceneManager& sceneManager, const SceneApplicationService& sceneApplicationService);

    [[nodiscard]] HandlerResult listScenes(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult getScene(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult listBuiltInLookups(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult applyScene(HttpRequestContext& context, JsonDocument&& body) const;
    [[nodiscard]] HandlerResult upsertScene(HttpRequestContext& context, RouteParameters&& params,
                                            JsonDocument&& body) const;
    [[nodiscard]] HandlerResult removeScene(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult getHomepageSceneIds(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult setHomepageSceneIds(HttpRequestContext& context, JsonDocument&& body) const;

    [[nodiscard]] bool setupHttp(lumalink::http::server::WebServerConfig& httpConfig);
    [[nodiscard]] bool setupOpenApi(openapi::OpenApiBuilder& accessor);

  private:
    SceneManager& sceneManager_;
    const SceneApplicationService& sceneApplicationService_;
};

} // namespace lumalink::module::http