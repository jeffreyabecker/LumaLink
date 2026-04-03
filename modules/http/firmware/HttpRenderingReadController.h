#pragma once

#include "kernel/RenderingManager.h"
#include "platform/IHttpServer.h"
#include "render/OutputFactory.h"

namespace PicoLED
{

class HttpRenderingReadController
{
  public:
    HttpRenderingReadController(RenderingManager& renderingManager, OutputFactory& outputFactory);

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);

  private:
    RenderingManager& renderingManager_;
    OutputFactory& outputFactory_;
};

} // namespace PicoLED