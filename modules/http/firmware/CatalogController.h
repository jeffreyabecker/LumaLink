#pragma once

#include <LumaLinkHttp.h>

#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "kernel/EffectManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/OpenApiBuilder.h"

namespace lumalink::module::http
{

struct HomepagePaletteCurationRequest
{
    std::vector<std::string> paletteIds;

     bool operator==(const HomepagePaletteCurationRequest& other) const = default;
};

using HomepagePaletteCurationRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"paletteIds", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

class CatalogController
{
  public:
    CatalogController(const EffectManager& effectManager, PaletteCatalogStore& paletteCatalogStore);

     HandlerResult getEffects(HttpRequestContext& context) const;
     HandlerResult getPalettes(HttpRequestContext& context) const;
     HandlerResult listStoppedPalettes(HttpRequestContext& context) const;
     HandlerResult getStoppedPalette(HttpRequestContext& context, RouteParameters&& params) const;
     HandlerResult upsertStoppedPalette(HttpRequestContext& context, RouteParameters&& params,
                                                     JsonDocument&& body) const;
     HandlerResult removeStoppedPalette(HttpRequestContext& context, RouteParameters&& params) const;
     HandlerResult getHomepagePaletteIds(HttpRequestContext& context) const;
     HandlerResult setHomepagePaletteIds(HttpRequestContext& context, JsonDocument&& body) const;

     bool setup(lumalink::http::server::WebServerConfig& httpConfig, openapi::OpenApiBuilder* accessor);

  private:
    const EffectManager& effectManager_;
    PaletteCatalogStore& paletteCatalogStore_;
};

} // namespace lumalink::module::http