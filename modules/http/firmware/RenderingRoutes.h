#pragma once

#include <LumaLinkHttp.h>

namespace lumalink::module::http
{

class RenderingMutationController;
class RenderingReadController;

[[nodiscard]] bool registerRenderingRoutes(RenderingReadController& readController,
                                           RenderingMutationController& mutationController,
                                           lumalink::http::server::WebServerConfig& httpConfig);

} // namespace lumalink::module::http