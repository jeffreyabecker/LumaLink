#pragma once

#include "config/RenderingConfigs.h"
#include "render/OutputJson.h"

namespace LumaLink
{

[[nodiscard]] inline JsonDocument makeOutputConfigDocument(const OutputDefinition& outputConfig)
{
    return cloneOutputDocument(outputConfig);
}

} // namespace LumaLink
