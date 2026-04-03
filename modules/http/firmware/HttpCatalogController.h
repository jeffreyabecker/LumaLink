#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include "modules/http/firmware/HttpCatalogService.h"
#include "platform/IHttpServer.h"

namespace PicoLED
{

class HttpCatalogController
{
  public:
    explicit HttpCatalogController(const HttpCatalogService& service);

    [[nodiscard]] HttpServerAdvanced::HandlerResult getEffects() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getPalettes() const;

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    const HttpCatalogService& service_;
};

} // namespace PicoLED