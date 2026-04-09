#pragma once

#include <LumaLinkHttp.h>

#include <ArduinoJson.h>

#include <string>

#include <LumaLinkJson.h>

#include "kernel/PresetValueStore.h"
#include "modules/http/firmware/HttpCommon.h"
#include "modules/http/firmware/HttpOpenApiAccessor.h"

namespace lumalink
{

struct PresetMutationRequest
{
    std::string key;
    JsonVariantConst value;
};

using PresetMutationRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"key", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"value", ScalarValueSpec>>;

class HttpPresetController
{
  public:
    explicit HttpPresetController(PresetValueStore& presetValueStore);

    [[nodiscard]] lumalink::http::handlers::HandlerResult listKeys(std::string_view startsWith) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getValue(std::string_view key) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult setValue(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult removeValue(std::string_view key) const;

    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(http::openapi::ModuleOpenApiBuilder* accessor) const;

  private:
    PresetValueStore& presetValueStore_;
};

} // namespace lumalink