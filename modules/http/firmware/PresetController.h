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

struct PresetMutationRequest
{
    std::string key;
    JsonVariantConst value;
};

using PresetMutationRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"key", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"value", ScalarValueSpec>>;

class PresetController
{
  public:
    explicit PresetController(PresetValueStore& presetValueStore);

    [[nodiscard]] HandlerResult listKeys(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult getValue(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult setValue(HttpRequestContext& context, JsonDocument&& body) const;
    [[nodiscard]] HandlerResult removeValue(HttpRequestContext& context, RouteParameters&& params) const;

    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(openapi::OpenApiBuilder* accessor) const;

  private:
    PresetValueStore& presetValueStore_;
};

} // namespace lumalink::module::http