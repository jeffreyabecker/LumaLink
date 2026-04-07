#pragma once

#include <LumaLinkHttp.h>

namespace PicoLED
{

class HttpRenderingMutationController;
class HttpRenderingReadController;

[[nodiscard]] bool registerRenderingHttpRoutes(HttpRenderingReadController& readController,
											   HttpRenderingMutationController& mutationController,
							   lumalink::http::server::WebServerConfig& httpConfig);

} // namespace PicoLED