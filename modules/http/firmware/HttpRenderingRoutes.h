#pragma once

#include <LumaLinkHttp.h>

namespace LumaLink
{

class HttpRenderingMutationController;
class HttpRenderingReadController;

[[nodiscard]] bool registerRenderingHttpRoutes(HttpRenderingReadController& readController,
											   HttpRenderingMutationController& mutationController,
							   lumalink::http::server::WebServerConfig& httpConfig);

} // namespace LumaLink