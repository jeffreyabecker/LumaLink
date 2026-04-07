#pragma once

#include "kernel/PresetValueStore.h"
#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include "platform/IHttpServer.h"

namespace PicoLED
{

class HttpPresetController
{
  public:
    explicit HttpPresetController(PresetValueStore& presetValueStore);

    [[nodiscard]] lumalink::http::handlers::HandlerResult listKeys(std::string_view startsWith) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getValue(std::string_view key) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult setValue(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult removeValue(std::string_view key) const;

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    PresetValueStore& presetValueStore_;
};

} // namespace PicoLED