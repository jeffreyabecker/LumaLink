#include "render/RenderCommand.h"

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool SetSegmentEnabledRenderCommand::applyTo(RenderPipelineState& state) const
{
    const auto iterator = state.runtimeSegments_.find(segmentKey);
    if (iterator == state.runtimeSegments_.end())
    {
        return false;
    }

    RenderSegmentState& runtimeSegment = iterator->second;
    if (runtimeSegment.enabled != enabled)
    {
        if (state.logger_ != nullptr)
        {
            state.logger_->debug("Segment {}: enabled={}", segmentKey, enabled);
        }
    }

    runtimeSegment.enabled = enabled;
    render::commands::resetSegmentRuntime(runtimeSegment);
    return true;
}

} // namespace lumalink
