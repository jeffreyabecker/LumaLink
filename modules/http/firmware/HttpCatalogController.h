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
    HttpCatalogController(const EffectManager& effectManager, PaletteCatalogStore& paletteCatalogStore);

    [[nodiscard]] lumalink::http::HandlerResult getEffects() const;
    [[nodiscard]] lumalink::http::HandlerResult getPalettes() const;
    [[nodiscard]] lumalink::http::HandlerResult listStoppedPalettes() const;
    [[nodiscard]] lumalink::http::HandlerResult getStoppedPalette(std::string_view paletteId) const;
    [[nodiscard]] lumalink::http::HandlerResult upsertStoppedPalette(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::HandlerResult removeStoppedPalette(std::string_view paletteId) const;
    [[nodiscard]] lumalink::http::HandlerResult getHomepagePaletteIds() const;
    [[nodiscard]] lumalink::http::HandlerResult setHomepagePaletteIds(JsonDocument&& body) const;

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    const EffectManager& effectManager_;
    PaletteCatalogStore& paletteCatalogStore_;
};

} // namespace PicoLED