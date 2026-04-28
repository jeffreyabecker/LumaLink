#include "render/RenderCommand.h"

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool SetSegmentRenderModeRenderCommand::applyTo(RenderPipelineState& state) const
{
    const auto iterator = state.segments.find(segmentKey);
    if (iterator == state.segments.end())
    {
        return false;
    }

    RenderSegmentState& runtimeSegment = iterator->second;
     state.logger.log<LogLevel::Debug>("Segment {} render mode: {}", segmentKey, static_cast<int>(renderMode));
    runtimeSegment.renderMode = renderMode;
    render::commands::resetSegmentRuntime(runtimeSegment);
    return true;
}

} // namespace lumalink
