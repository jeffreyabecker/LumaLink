#pragma once

#include "ICreateRenderingResources.h"
#include "Logger.h"
#include "modules/effects_core/firmware/CatalogManager.h"
#include "modules/effects_core/firmware/ServiceTags.h"
#include "module/ServiceRegistry.h"
#include "modules/outputs/firmware/OutputsModule.h"

namespace lumalink::test
{

inline bool beginPaletteCatalogWithBuiltIns(lumalink::effects::CatalogManager& catalogManager,
                                            ICreateRenderingResources& renderingResources)
{
    ServiceRegistry services;
    services.set(service_tags::CatalogManager, catalogManager);
    services.set(service_tags::ICreateRenderingResources, renderingResources);

    Logger logger;
    OutputsModule outputsModule(logger);
    return outputsModule.initialize(services);
}

inline bool beginPaletteCatalogWithBuiltIns(lumalink::effects::CatalogManager& catalogManager)
{
    return beginPaletteCatalogWithBuiltIns(catalogManager, catalogManager);
}

} // namespace lumalink::test