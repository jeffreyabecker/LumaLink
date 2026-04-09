#pragma once

#include <LumaLinkHttp.h>

#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "kernel/SceneApplicationService.h"
#include "kernel/SceneJsonSpecs.h"
#include "kernel/SceneManager.h"
#include "modules/http/firmware/HttpOpenApiAccessor.h"

namespace lumalink
{

struct HomepageSceneCurationRequest
{
    std::vector<std::string> sceneIds;

    [[nodiscard]] bool operator==(const HomepageSceneCurationRequest& other) const = default;
};

using HomepageSceneCurationRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"sceneIds", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

class HttpSceneController
{
  public:
    HttpSceneController(SceneManager& sceneManager, const SceneApplicationService& sceneApplicationService);

    [[nodiscard]] lumalink::http::handlers::HandlerResult listScenes() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getScene(std::string_view sceneId) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult listBuiltInLookups() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult applyScene(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult upsertScene(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult removeScene(std::string_view sceneId) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getHomepageSceneIds() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult setHomepageSceneIds(JsonDocument&& body) const;

    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(http::openapi::ModuleOpenApiBuilder* accessor) const;

  private:
    SceneManager& sceneManager_;
    const SceneApplicationService& sceneApplicationService_;
};

} // namespace lumalink