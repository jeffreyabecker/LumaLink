#pragma once

#include <LumaLinkHttp.h>

#include <ArduinoJson.h>

#include <string>

#include <LumaLinkJson.h>

#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/OpenApiBuilder.h"
#include "PresetValueStore.h"

namespace lumalink::module::http
{

class PresetController
{
  public:
    explicit PresetController(PresetValueStore& presetValueStore);

     HandlerResult listKeys(HttpRequestContext& context) const;
     HandlerResult getValue(HttpRequestContext& context, RouteParameters&& params) const;
     HandlerResult setValue(HttpRequestContext& context, RouteParameters&& params,
                                         JsonDocument&& body) const;
     HandlerResult removeValue(HttpRequestContext& context, RouteParameters&& params) const;

     bool setup(lumalink::http::server::WebServerConfig& httpConfig, openapi::OpenApiBuilder* accessor);
     static bool setup(openapi::OpenApiBuilder& openApiBuilder);

  private:
    PresetValueStore& presetValueStore_;
};

} // namespace lumalink::module::http
