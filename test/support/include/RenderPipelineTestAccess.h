#pragma once

#include <map>

#include "render/RenderPipeline.h"

namespace lumalink
{

struct RenderPipelineTestAccess
{
    static const std::map<std::string, SegmentRendering>& runtimeSegments(const RenderPipeline& pipeline)
    {
        return pipeline.runtimeSegments();
    }

    static std::map<std::string, SegmentRendering>& runtimeSegments(RenderPipeline& pipeline)
    {
        return pipeline.segments;
    }

    static uint32_t pipelineTickIndex(const RenderPipeline& pipeline) { return pipeline.currentTickIndex(); }
};

} // namespace lumalink