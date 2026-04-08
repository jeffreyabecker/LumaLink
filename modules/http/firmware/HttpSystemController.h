#pragma once

#include <LumaLinkHttp.h>

#include "kernel/SystemControlService.h"
#include "modules/http/firmware/HttpOpenApiAccessor.h"

namespace lumalink
{

class HttpSystemController
{
  public:
    explicit HttpSystemController(const SystemControlService& service);

    [[nodiscard]] lumalink::http::handlers::HandlerResult getRuntimeStatus() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult requestShutdown() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult requestReboot() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getGlobalLight() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult setGlobalLightPower(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult setGlobalBrightness(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getHardware() const;

    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);
    // Register OpenAPI fragments for this controller with the provided accessor.
    [[nodiscard]] bool registerOpenApi(http::openapi::OpenApiBuilder* accessor) const;

  private:
    const SystemControlService& service_;
};

} // namespace lumalink