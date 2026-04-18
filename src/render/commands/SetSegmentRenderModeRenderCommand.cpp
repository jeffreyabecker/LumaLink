#include "render/RenderCommand.h"

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool SetSegmentRenderModeRenderCommand::applyTo(RenderPipelineState& state) const
{
    const auto iterator = state.runtimeSegments_.find(segmentKey);
    if (iterator == state.runtimeSegments_.end())
    {
        return false;
    }

    RenderSegmentState& runtimeSegment = iterator->second;
    if (state.logger_ != nullptr)
    {
        state.logger_->debug("Segment {} render mode: {}", segmentKey, static_cast<int>(renderMode));
    }
    runtimeSegment.renderMode = renderMode;
    render::commands::resetSegmentRuntime(runtimeSegment);
    return true;
}

} // namespace lumalink
