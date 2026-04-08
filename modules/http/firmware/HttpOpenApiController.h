#pragma once

#include <LumaLinkHttp.h>

#include "modules/http/firmware/HttpOpenApiAccessor.h"

namespace lumalink
{

class OpenApiController
{
  public:
    explicit OpenApiController(http::openapi::OpenApiBuilder* accessor = nullptr) : accessor_(accessor) {}

    void setAccessor(http::openapi::OpenApiBuilder* accessor) { accessor_ = accessor; }

    [[nodiscard]] lumalink::http::handlers::HandlerResult getOpenApiDocument() const;
    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);

  private:
    http::openapi::OpenApiBuilder* accessor_ = nullptr;
};

} // namespace lumalink