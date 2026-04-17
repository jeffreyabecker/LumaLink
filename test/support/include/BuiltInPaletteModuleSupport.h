#pragma once

#include "Logger.h"
#include "modules/effects_core/firmware/PaletteCatalogStore.h"
#include "module/ServiceRegistry.h"
#include "modules/outputs/firmware/OutputsModule.h"
#include "render/OutputFactory.h"

namespace lumalink::test
{

 inline bool beginPaletteCatalogWithBuiltIns(PaletteCatalogStore& paletteCatalogStore,
                                                          OutputFactory& outputFactory)
{
    ServiceRegistry services;
    services.set(ServiceRegistry::PaletteCatalogStoreServiceTag, paletteCatalogStore);
    services.set(ServiceRegistry::OutputFactoryServiceTag, outputFactory);

    Logger logger;
    OutputsModule outputsModule(logger);
    return outputsModule.initialize(services);
}

 inline bool beginPaletteCatalogWithBuiltIns(PaletteCatalogStore& paletteCatalogStore)
{
    Logger logger;
    OutputFactory outputFactory(logger);
    return beginPaletteCatalogWithBuiltIns(paletteCatalogStore, outputFactory);
}

} // namespace lumalink::test