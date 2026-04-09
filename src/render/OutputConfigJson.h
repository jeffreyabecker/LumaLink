#pragma once

#include "config/RenderingConfigs.h"

namespace lumalink
{

[[nodiscard]] inline JsonDocument makeOutputConfigDocument(const OutputDefinition& outputConfig)
{
    JsonDocument document;
    const auto encoded = lumalink::json::serialize<OutputDefinitionSpec>(outputConfig, document);
    if (!encoded.has_value())
    {
        document.clear();
    }

    return document;
}

[[nodiscard]] inline JsonDocument cloneOutputDocument(const OutputDefinition& outputConfig)
{
    return makeOutputConfigDocument(outputConfig);
}

} // namespace lumalink
