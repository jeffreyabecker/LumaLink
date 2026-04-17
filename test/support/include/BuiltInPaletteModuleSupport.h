#pragma once

#include "ICreateRenderingResources.h"
#include "Logger.h"
#include "modules/effects_core/firmware/CatalogManager.h"
#include "module/ServiceRegistry.h"
#include "modules/outputs/firmware/OutputsModule.h"

namespace lumalink::test
{

inline bool beginPaletteCatalogWithBuiltIns(lumalink::effects::CatalogManager& catalogManager,
                                            ICreateRenderingResources& renderingResources)
{
    ServiceRegistry services;
    services.set(ServiceRegistry::CatalogManagerServiceTag, catalogManager);
    services.set(ServiceRegistry::ICreateRenderingResourcesServiceTag, renderingResources);

    Logger logger;
    OutputsModule outputsModule(logger);
    return outputsModule.initialize(services);
}

inline bool beginPaletteCatalogWithBuiltIns(lumalink::effects::CatalogManager& catalogManager)
{
    return beginPaletteCatalogWithBuiltIns(catalogManager, catalogManager);
}

} // namespace lumalink::test