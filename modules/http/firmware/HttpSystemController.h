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

    [[nodiscard]] lumalink::http::HandlerResult getRuntimeStatus() const;
    [[nodiscard]] lumalink::http::HandlerResult requestShutdown() const;
    [[nodiscard]] lumalink::http::HandlerResult requestReboot() const;
    [[nodiscard]] lumalink::http::HandlerResult getGlobalLight() const;
    [[nodiscard]] lumalink::http::HandlerResult setGlobalLightPower(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::HandlerResult setGlobalBrightness(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::HandlerResult getHardware() const;

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);
    // Register OpenAPI fragments for this controller with the provided accessor.
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    const SystemControlService& service_;
};

} // namespace PicoLED