#pragma once

#include "config/RenderingConfigs.h"
#include "render/OutputJson.h"

namespace PicoLED
{

[[nodiscard]] inline JsonDocument makeOutputConfigDocument(const OutputDefinition& outputConfig)
{
    return cloneOutputDocument(outputConfig);
}

} // namespace PicoLED
