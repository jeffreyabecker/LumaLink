#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include "platform/IHttpServer.h"

namespace PicoLED
{

class HttpOpenApiController
{
  public:
    explicit HttpOpenApiController(IHttpOpenApiAccessor* accessor = nullptr) : accessor_(accessor) {}

    void setAccessor(IHttpOpenApiAccessor* accessor) { accessor_ = accessor; }

    [[nodiscard]] HttpServerAdvanced::HandlerResult getOpenApiDocument() const;
    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);

  private:
    IHttpOpenApiAccessor* accessor_ = nullptr;
};

} // namespace PicoLED