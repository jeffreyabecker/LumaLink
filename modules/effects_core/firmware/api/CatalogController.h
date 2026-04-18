#pragma once

#include <LumaLinkHttp.h>

#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "modules/effects_core/firmware/CatalogManager.h"
#include "modules/effects_core/firmware/CatalogSpecs.h"
#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/OpenApiBuilder.h"

namespace lumalink::module::http
{

struct HomepagePaletteCurationRequest
{
    std::vector<std::string> paletteIds;

    bool operator==(const HomepagePaletteCurationRequest& other) const = default;
};

using HomepagePaletteCurationRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"paletteIds", lumalink::effects::PaletteIdListSpec>>;

class CatalogController
{
  public:
    explicit CatalogController(lumalink::effects::CatalogManager& catalogManager);

    [[nodiscard]] HandlerResult getEffects(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult getPalettes(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult upsertPalette(HttpRequestContext& context, RouteParameters&& params,
                                              JsonDocument&& body) const;
    [[nodiscard]] HandlerResult removePalette(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult getHomepagePaletteIds(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult setHomepagePaletteIds(HttpRequestContext& context, JsonDocument&& body) const;

    [[nodiscard]] bool setupHttp(lumalink::http::server::WebServerConfig& httpConfig);
    [[nodiscard]] bool setupOpenApi(openapi::OpenApiBuilder& accessor);

  private:
    lumalink::effects::CatalogManager& catalogManager_;
};

} // namespace lumalink::module::http