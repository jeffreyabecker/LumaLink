#include "render/RenderCommand.h"

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool SetSegmentEffectStageRenderCommand::applyTo(RenderPipelineState& state,
                                                 RenderPipelineDependencies& dependencies) const
{
    const auto iterator = state.runtimeSegments_.find(segmentKey);
    if (iterator == state.runtimeSegments_.end())
    {
        return false;
    }

    RenderSegmentState& runtimeSegment = iterator->second;
    dependencies.logger.debug("Segment {} effect stage[{}]: effectId={} enabled={}", segmentKey, stageIndex,
                              effectStage.requestedEffectId, effectStage.enabled);

    while (runtimeSegment.effectStages.size() <= stageIndex)
    {
        runtimeSegment.effectStages.push_back(nullptr);
    }

    runtimeSegment.effectStages[stageIndex] = render::commands::makeEffectStageRuntime(dependencies, effectStage);
    render::commands::resetSegmentRuntime(runtimeSegment);
    return true;
}

} // namespace lumalink
