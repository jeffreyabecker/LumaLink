#include "render/RenderCommand.h"

#include <cstddef>

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool DeleteSegmentEffectStageRenderCommand::applyTo(RenderPipelineState& state) const
{
    const auto iterator = state.segments.find(segmentKey);
    if (iterator == state.segments.end() || stageIndex >= iterator->second.effectStages.size())
    {
        return false;
    }

    RenderSegmentState& runtimeSegment = iterator->second;
    state.logger.log<LogLevel::Debug>("Segment {} deleted effect stage[{}]", segmentKey, stageIndex);
    runtimeSegment.effectStages.erase(runtimeSegment.effectStages.begin() + static_cast<std::ptrdiff_t>(stageIndex));
    render::commands::resetSegmentRuntime(runtimeSegment);
    return true;
}

} // namespace lumalink
