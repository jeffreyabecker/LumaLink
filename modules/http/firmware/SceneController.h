#pragma once

#include <LumaLinkHttp.h>

#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "kernel/SceneApplicationService.h"
#include "kernel/SceneJsonSpecs.h"
#include "kernel/SceneManager.h"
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
    lumalink::json::spec::field<"sceneIds", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

class SceneController
{
  public:
    SceneController(SceneManager& sceneManager, const SceneApplicationService& sceneApplicationService);

     HandlerResult listScenes(HttpRequestContext& context) const;
     HandlerResult getScene(HttpRequestContext& context, RouteParameters&& params) const;
     HandlerResult listBuiltInLookups(HttpRequestContext& context) const;
     HandlerResult applyScene(HttpRequestContext& context, JsonDocument&& body) const;
     HandlerResult upsertScene(HttpRequestContext& context, RouteParameters&& params, JsonDocument&& body) const;
     HandlerResult removeScene(HttpRequestContext& context, RouteParameters&& params) const;
     HandlerResult getHomepageSceneIds(HttpRequestContext& context) const;
     HandlerResult setHomepageSceneIds(HttpRequestContext& context, JsonDocument&& body) const;

     bool setup(lumalink::http::server::WebServerConfig& httpConfig, openapi::OpenApiBuilder* accessor);

  private:
    SceneManager& sceneManager_;
    const SceneApplicationService& sceneApplicationService_;
};

} // namespace lumalink::module::http