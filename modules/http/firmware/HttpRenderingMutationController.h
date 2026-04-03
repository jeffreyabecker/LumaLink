#pragma once

#include "kernel/RenderingManager.h"
#include "platform/IHttpServer.h"

namespace PicoLED
{

class HttpRenderingMutationController
{
  public:
    explicit HttpRenderingMutationController(RenderingManager& renderingManager);

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);

  private:
    RenderingManager& renderingManager_;
};

} // namespace PicoLED