#include "modules/http/firmware/HttpRenderingRoutes.h"

#include "kernel/RenderingManager.h"
#include "modules/http/firmware/HttpRenderingMutationController.h"
#include "modules/http/firmware/HttpRenderingReadController.h"
#include "render/OutputFactory.h"

namespace PicoLED
{

bool registerRenderingHttpRoutes(ServiceRegistry& services, HttpServerConfig& httpConfig)
{
    auto* renderingManager = services.find<RenderingManager>(ServiceRegistry::RenderingManagerServiceTag);
    auto* outputFactory = services.find<OutputFactory>(ServiceRegistry::OutputFactoryServiceTag);
    if (renderingManager == nullptr || outputFactory == nullptr)
    {
        return false;
    }

    HttpRenderingReadController readController(*renderingManager, *outputFactory);
    HttpRenderingMutationController mutationController(*renderingManager);
    return readController.registerRoutes(httpConfig) && mutationController.registerRoutes(httpConfig);
}

} // namespace PicoLED