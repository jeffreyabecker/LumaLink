#include "render/RenderCommand.h"

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool SetSegmentEnabledRenderCommand::applyTo(RenderPipelineState& state,
                                             RenderPipelineDependencies& dependencies) const
{
    const auto iterator = state.runtimeSegments_.find(segmentKey);
    if (iterator == state.runtimeSegments_.end())
    {
        return false;
    }

    RenderSegmentState& runtimeSegment = iterator->second;
    if (runtimeSegment.enabled != enabled)
    {
        dependencies.logger.debug("Segment {}: enabled={}", segmentKey, enabled);
    }

    runtimeSegment.enabled = enabled;
    render::commands::resetSegmentRuntime(runtimeSegment);
    return true;
}

} // namespace lumalink
