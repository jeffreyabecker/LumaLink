#pragma once

#include "ICreateRenderingResources.h"

#include "Logger.h"

namespace lumalink
{

struct RenderPipelineDependencies
{
    const ICreateRenderingResources& renderingResources;
    Logger& logger;
};

} // namespace lumalink
