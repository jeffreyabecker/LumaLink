#pragma once

#include <map>

#include "render/RenderPipeline.h"

namespace lumalink
{

struct RenderPipelineTestAccess
{
    static const std::map<std::string, RenderSegmentState>& runtimeSegments(const RenderPipeline& pipeline)
    {
        return pipeline.runtimeSegments();
    }

    static std::map<std::string, RenderSegmentState>& runtimeSegments(RenderPipeline& pipeline)
    {
        return pipeline.state_.runtimeSegments_;
    }

    static bool applyCommand(RenderPipeline& pipeline, const RenderCommand& command)
    {
        return pipeline.applyCommand(command);
    }

    static uint32_t pipelineTickIndex(const RenderPipeline& pipeline) { return pipeline.pipelineTickIndex_; }
};

} // namespace lumalink