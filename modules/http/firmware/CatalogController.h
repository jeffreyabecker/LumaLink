#pragma once

#include <LumaLinkHttp.h>

#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "kernel/EffectManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "kernel/PaletteCatalogStoreJsonSpecs.h"
#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/OpenApiAccessor.h"

namespace lumalink::module::http
{

struct HomepagePaletteCurationRequest
{
    std::vector<std::string> paletteIds;

    [[nodiscard]] bool operator==(const HomepagePaletteCurationRequest& other) const = default;
};

using HomepagePaletteCurationRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"paletteIds", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

class CatalogController
{
  public:
    CatalogController(const EffectManager& effectManager, PaletteCatalogStore& paletteCatalogStore);

    [[nodiscard]] HandlerResult getEffects(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult getPalettes(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult listStoppedPalettes(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult getStoppedPalette(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult upsertStoppedPalette(HttpRequestContext& context, RouteParameters&& params,
                             JsonDocument&& body) const;
    [[nodiscard]] HandlerResult removeStoppedPalette(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult getHomepagePaletteIds(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult setHomepagePaletteIds(HttpRequestContext& context, JsonDocument&& body) const;

    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(openapi::OpenApiBuilder* accessor) const;

  private:
    const EffectManager& effectManager_;
    PaletteCatalogStore& paletteCatalogStore_;
};

} // namespace lumalink::module::http