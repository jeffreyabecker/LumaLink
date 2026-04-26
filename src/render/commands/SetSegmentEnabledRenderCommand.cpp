#include "render/RenderCommand.h"

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool SetSegmentEnabledRenderCommand::applyTo(RenderPipelineState& state) const
{
    const auto iterator = state.segments.find(segmentKey);
    if (iterator == state.segments.end())
    {
        return false;
    }

    RenderSegmentState& runtimeSegment = iterator->second;
    if (runtimeSegment.enabled != enabled)
    {
        state.logger.log<LogLevel::Debug>("Segment {}: enabled={}", segmentKey, enabled);
    }

    runtimeSegment.enabled = enabled;
    render::commands::resetSegmentRuntime(runtimeSegment);
    return true;
}

} // namespace lumalink
