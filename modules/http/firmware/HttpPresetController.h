#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include "modules/http/firmware/HttpPresetService.h"
#include "platform/IHttpServer.h"

namespace PicoLED
{

class HttpPresetController
{
  public:
    explicit HttpPresetController(const HttpPresetService& service);

    [[nodiscard]] HttpServerAdvanced::HandlerResult listKeys(std::string_view startsWith) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getValue(std::string_view key) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult setValue(JsonDocument&& body) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult removeValue(std::string_view key) const;

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    const HttpPresetService& service_;
};

} // namespace PicoLED