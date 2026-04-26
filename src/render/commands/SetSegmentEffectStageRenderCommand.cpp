#include "render/RenderCommand.h"

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool SetSegmentEffectStageRenderCommand::applyTo(RenderPipelineState& state) const
{
    const auto iterator = state.segments.find(segmentKey);
    if (iterator == state.segments.end())
    {
        return false;
    }

    RenderSegmentState& runtimeSegment = iterator->second;
    state.logger.log<LogLevel::Debug>("Segment {} effect stage[{}]: effectId={} enabled={}", segmentKey, stageIndex,
                                      effectStage.requestedEffectId, effectStage.enabled);

    while (runtimeSegment.effectStages.size() <= stageIndex)
    {
        runtimeSegment.effectStages.push_back(nullptr);
    }

    runtimeSegment.effectStages[stageIndex] = render::commands::makeEffectStageRuntime(state, effectStage);
    render::commands::resetSegmentRuntime(runtimeSegment);
    return true;
}

} // namespace lumalink
