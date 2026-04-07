#pragma once

#include <LumaLinkHttp.h>

#include "modules/http/firmware/HttpOpenApiAccessor.h"

namespace lumalink
{

class HttpOpenApiController
{
  public:
    explicit HttpOpenApiController(IHttpOpenApiAccessor* accessor = nullptr) : accessor_(accessor) {}

    void setAccessor(IHttpOpenApiAccessor* accessor) { accessor_ = accessor; }

    [[nodiscard]] lumalink::http::handlers::HandlerResult getOpenApiDocument() const;
    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);

  private:
    IHttpOpenApiAccessor* accessor_ = nullptr;
};

} // namespace lumalink