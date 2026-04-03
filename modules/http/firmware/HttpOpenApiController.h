#pragma once

#include "platform/IHttpServer.h"

namespace PicoLED
{

class HttpOpenApiController
{
  public:
    HttpOpenApiController() = default;

    [[nodiscard]] HttpServerAdvanced::HandlerResult getOpenApiDocument() const;
    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);
};

} // namespace PicoLED