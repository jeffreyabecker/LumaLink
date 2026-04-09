#pragma once

#include <LumaLinkHttp.h>

#include <ArduinoJson.h>

#include <string>

#include <LumaLinkJson.h>

#include "kernel/PresetValueStore.h"
#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/OpenApiAccessor.h"

namespace lumalink::module::http
{

class PresetController
{
  public:
    explicit PresetController(PresetValueStore& presetValueStore);

    [[nodiscard]] HandlerResult listKeys(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult getValue(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult setValue(HttpRequestContext& context, RouteParameters&& params,
                                         JsonDocument&& body) const;
    [[nodiscard]] HandlerResult removeValue(HttpRequestContext& context, RouteParameters&& params) const;

    [[nodiscard]] bool setup(lumalink::http::server::WebServerConfig& httpConfig, openapi::OpenApiBuilder* accessor);

  private:
    PresetValueStore& presetValueStore_;
};

} // namespace lumalink::module::http
