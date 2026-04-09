#pragma once

#include <LumaLinkHttp.h>

#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "kernel/EffectManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "kernel/PaletteCatalogStoreJsonSpecs.h"
#include "modules/http/firmware/HttpOpenApiAccessor.h"

namespace lumalink
{

struct HomepagePaletteCurationRequest
{
    std::vector<std::string> paletteIds;

    [[nodiscard]] bool operator==(const HomepagePaletteCurationRequest& other) const = default;
};

using HomepagePaletteCurationRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"paletteIds", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

class HttpCatalogController
{
  public:
    HttpCatalogController(const EffectManager& effectManager, PaletteCatalogStore& paletteCatalogStore);

    [[nodiscard]] lumalink::http::handlers::HandlerResult getEffects() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getPalettes() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult listStoppedPalettes() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getStoppedPalette(std::string_view paletteId) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult upsertStoppedPalette(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult removeStoppedPalette(std::string_view paletteId) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getHomepagePaletteIds() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult setHomepagePaletteIds(JsonDocument&& body) const;

    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(http::openapi::ModuleOpenApiBuilder* accessor) const;

  private:
    const EffectManager& effectManager_;
    PaletteCatalogStore& paletteCatalogStore_;
};

} // namespace lumalink