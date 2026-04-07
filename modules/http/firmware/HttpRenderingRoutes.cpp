#include "modules/http/firmware/HttpRenderingRoutes.h"

#include "modules/http/firmware/HttpRenderingMutationController.h"
#include "modules/http/firmware/HttpRenderingReadController.h"

namespace lumalink
{

bool registerRenderingHttpRoutes(HttpRenderingReadController& readController,
                                 HttpRenderingMutationController& mutationController,
                                 lumalink::http::server::WebServerConfig& httpConfig)
{
    return readController.registerRoutes(httpConfig) && mutationController.registerRoutes(httpConfig);
}

} // namespace lumalink