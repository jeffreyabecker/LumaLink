#include "modules/http/firmware/RenderingRoutes.h"

#include "modules/http/firmware/RenderingMutationController.h"
#include "modules/http/firmware/RenderingReadController.h"

namespace lumalink::module::http
{

bool registerRenderingRoutes(RenderingReadController& readController, RenderingMutationController& mutationController,
                             lumalink::http::server::WebServerConfig& httpConfig)
{
    return readController.registerRoutes(httpConfig) && mutationController.registerRoutes(httpConfig);
}

} // namespace lumalink::module::http