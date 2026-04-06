#pragma once

#include "kernel/SystemControlService.h"
#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include "platform/IHttpServer.h"

namespace PicoLED
{

class HttpSystemController
{
  public:
    explicit HttpSystemController(const SystemControlService& service);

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
    const SystemControlService& service_;
};

} // namespace PicoLED