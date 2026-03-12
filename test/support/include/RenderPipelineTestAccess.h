#pragma once

#include "render/RenderPipeline.h"

namespace PicoLED
{

struct RenderPipelineTestAccess
{
    static bool adoptOutputsBuildResult(RenderPipeline& pipeline, OutputBuildResult buildResult)
    {
        return pipeline.adoptOutputsBuildResult(std::move(buildResult));
    }

    static const OutputBuildResult& outputs(const RenderPipeline& pipeline)
    {
        return pipeline.outputs();
    }
};

} // namespace PicoLED