#pragma once

#include <map>

#include "render/RenderPipeline.h"

namespace PicoLED
{

struct RenderPipelineTestAccess
{
    static bool adoptOutputsBuildResult(RenderPipeline& pipeline, OutputBuildResult buildResult)
    {
        return pipeline.adoptOutputsBuildResult(std::move(buildResult));
    }

    static const OutputBuildResult& outputs(const RenderPipeline& pipeline) { return pipeline.outputs(); }

    static const std::map<std::string, RenderSegmentState>& runtimeSegments(const RenderPipeline& pipeline)
    {
        return pipeline.runtimeSegments();
    }
};

} // namespace PicoLED