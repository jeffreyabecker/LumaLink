#pragma once

#include "kernel/PaletteCatalogStore.h"
#include "module/ServiceRegistry.h"
#include "modules/outputs/firmware/OutputsModule.h"
#include "render/OutputFactory.h"

namespace lumalink::test
{

[[nodiscard]] inline bool beginPaletteCatalogWithBuiltIns(PaletteCatalogStore& paletteCatalogStore,
                                                          OutputFactory& outputFactory)
{
    ServiceRegistry services;
    services.set(ServiceRegistry::PaletteCatalogStoreServiceTag, paletteCatalogStore);
    services.set(ServiceRegistry::OutputFactoryServiceTag, outputFactory);

    OutputsModule outputsModule;
    return outputsModule.initialize(services) && paletteCatalogStore.begin();
}

[[nodiscard]] inline bool beginPaletteCatalogWithBuiltIns(PaletteCatalogStore& paletteCatalogStore)
{
    OutputFactory outputFactory;
    return beginPaletteCatalogWithBuiltIns(paletteCatalogStore, outputFactory);
}

} // namespace lumalink::test