#pragma once

#include <LumaLinkHttp.h>

#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "kernel/SceneApplicationService.h"
#include "kernel/SceneJsonSpecs.h"
#include "kernel/SceneManager.h"
#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/OpenApiAccessor.h"

namespace lumalink::module::http
{

struct HomepageSceneCurationRequest
{
    std::vector<std::string> sceneIds;

    [[nodiscard]] bool operator==(const HomepageSceneCurationRequest& other) const = default;
};

using HomepageSceneCurationRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"sceneIds", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

class SceneController
{
  public:
    SceneController(SceneManager& sceneManager, const SceneApplicationService& sceneApplicationService);

    [[nodiscard]] HandlerResult listScenes(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult getScene(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult listBuiltInLookups(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult applyScene(HttpRequestContext& context, JsonDocument&& body) const;
    [[nodiscard]] HandlerResult upsertScene(HttpRequestContext& context, RouteParameters&& params, JsonDocument&& body) const;
    [[nodiscard]] HandlerResult removeScene(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult getHomepageSceneIds(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult setHomepageSceneIds(HttpRequestContext& context, JsonDocument&& body) const;

    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(openapi::OpenApiBuilder* accessor) const;

  private:
    SceneManager& sceneManager_;
    const SceneApplicationService& sceneApplicationService_;
};

} // namespace lumalink::module::http