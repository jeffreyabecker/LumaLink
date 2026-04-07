#pragma once

#include "kernel/SceneApplicationService.h"
#include "kernel/SceneManager.h"
#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include "platform/IHttpServer.h"

namespace PicoLED
{

class HttpSceneController
{
  public:
    HttpSceneController(SceneManager& sceneManager, const SceneApplicationService& sceneApplicationService);

    [[nodiscard]] lumalink::http::HandlerResult listScenes() const;
    [[nodiscard]] lumalink::http::HandlerResult getScene(std::string_view sceneId) const;
    [[nodiscard]] lumalink::http::HandlerResult listBuiltInLookups() const;
    [[nodiscard]] lumalink::http::HandlerResult applyScene(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::HandlerResult upsertScene(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::HandlerResult removeScene(std::string_view sceneId) const;
    [[nodiscard]] lumalink::http::HandlerResult getHomepageSceneIds() const;
    [[nodiscard]] lumalink::http::HandlerResult setHomepageSceneIds(JsonDocument&& body) const;

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    SceneManager& sceneManager_;
    const SceneApplicationService& sceneApplicationService_;
};

} // namespace PicoLED