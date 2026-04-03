#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include "modules/http/firmware/HttpSystemService.h"
#include "platform/IHttpServer.h"

namespace PicoLED
{

class HttpSystemController
{
  public:
    explicit HttpSystemController(const HttpSystemService& service);

    [[nodiscard]] HttpServerAdvanced::HandlerResult getRuntimeStatus() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult requestShutdown() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult requestReboot() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getGlobalLight() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult setGlobalLightPower(JsonDocument&& body) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult setGlobalBrightness(JsonDocument&& body) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult getHardware() const;

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);
    // Register OpenAPI fragments for this controller with the provided accessor.
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    const HttpSystemService& service_;
};

} // namespace PicoLED