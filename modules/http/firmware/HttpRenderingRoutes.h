#pragma once

#include "platform/IHttpServer.h"

namespace PicoLED
{

class HttpRenderingMutationController;
class HttpRenderingReadController;

[[nodiscard]] bool registerRenderingHttpRoutes(HttpRenderingReadController& readController,
											   HttpRenderingMutationController& mutationController,
											   HttpServerConfig& httpConfig);

} // namespace PicoLED