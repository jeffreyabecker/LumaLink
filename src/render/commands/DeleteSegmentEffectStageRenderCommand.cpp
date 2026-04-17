#include "render/RenderCommand.h"

#include <cstddef>

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool DeleteSegmentEffectStageRenderCommand::applyTo(RenderPipelineState& state,
                                                    RenderPipelineDependencies& dependencies) const
{
    const auto iterator = state.runtimeSegments_.find(segmentKey);
    if (iterator == state.runtimeSegments_.end() || stageIndex >= iterator->second.effectStages.size())
    {
        return false;
    }

    RenderSegmentState& runtimeSegment = iterator->second;
    dependencies.logger.debug("Segment {} deleted effect stage[{}]", segmentKey, stageIndex);
    runtimeSegment.effectStages.erase(runtimeSegment.effectStages.begin() + static_cast<std::ptrdiff_t>(stageIndex));
    render::commands::resetSegmentRuntime(runtimeSegment);
    return true;
}

} // namespace lumalink
