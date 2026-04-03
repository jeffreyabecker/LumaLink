#pragma once

#include "module/ServiceRegistry.h"
#include "platform/IHttpServer.h"

namespace PicoLED
{

[[nodiscard]] bool registerRenderingHttpRoutes(ServiceRegistry& services, HttpServerConfig& httpConfig);

} // namespace PicoLED