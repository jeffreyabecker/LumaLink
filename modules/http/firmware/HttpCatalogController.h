#pragma once

#include "kernel/EffectManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include "platform/IHttpServer.h"

namespace PicoLED
{

class HttpCatalogController
{
  public:
    HttpCatalogController(const EffectManager& effectManager, const PaletteCatalogStore& paletteCatalogStore);

    [[nodiscard]] HttpServerAdvanced::HandlerResult getEffects() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getPalettes() const;

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    const EffectManager& effectManager_;
    const PaletteCatalogStore& paletteCatalogStore_;
};

} // namespace PicoLED