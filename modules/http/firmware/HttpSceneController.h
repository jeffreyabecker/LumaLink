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

    [[nodiscard]] HttpServerAdvanced::HandlerResult listScenes() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getScene(std::string_view sceneId) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult listBuiltInLookups() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult applyScene(JsonDocument&& body) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult upsertScene(JsonDocument&& body) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult removeScene(std::string_view sceneId) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getHomepageSceneIds() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult setHomepageSceneIds(JsonDocument&& body) const;

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    SceneManager& sceneManager_;
    const SceneApplicationService& sceneApplicationService_;
};

} // namespace PicoLED