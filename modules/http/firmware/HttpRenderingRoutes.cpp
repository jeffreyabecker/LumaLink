#include "modules/http/firmware/HttpRenderingRoutes.h"

#include "modules/http/firmware/HttpRenderingMutationController.h"
#include "modules/http/firmware/HttpRenderingReadController.h"

namespace PicoLED
{

bool registerRenderingHttpRoutes(HttpRenderingReadController& readController,
                                 HttpRenderingMutationController& mutationController, HttpServerConfig& httpConfig)
{
    return readController.registerRoutes(httpConfig) && mutationController.registerRoutes(httpConfig);
}

} // namespace PicoLED