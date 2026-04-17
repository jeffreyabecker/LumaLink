#pragma once

#include "ICreatePalettes.h"
#include "IFindEffectRegistrations.h"
#include "Logger.h"

namespace lumalink
{

class ICreateOutputBusses;

struct RenderPipelineDependencies
{
    ICreateOutputBusses& outputFactory;
    const IFindEffectRegistrations& effectManager;
    const ICreatePalettes& paletteCatalogStore;
    Logger& logger;
};

} // namespace lumalink
