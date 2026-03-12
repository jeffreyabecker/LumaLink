#pragma once

#include "output/OutputManager.h"

namespace PicoLED
{

struct OutputManagerTestAccess
{
    static bool adoptOutputsBuildResult(OutputManager& manager, OutputBuildResult buildResult)
    {
        return manager.adoptOutputsBuildResult(std::move(buildResult));
    }
};

} // namespace PicoLED