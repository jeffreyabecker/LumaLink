#include "render/RenderCommand.h"

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool SetSegmentPaletteRenderCommand::applyTo(RenderPipelineState& state,
                                             RenderPipelineDependencies& dependencies) const
{
    const auto iterator = state.runtimeSegments_.find(segmentKey);
    if (iterator == state.runtimeSegments_.end())
    {
        return false;
    }

    RenderSegmentState& runtimeSegment = iterator->second;
    dependencies.logger.debug("Segment {} palette: source={} params={}",
                              segmentKey, paletteSource, paletteParameters.size());

    runtimeSegment.palette = render::commands::resolvePalette(dependencies, paletteSource);
    render::commands::applyPaletteParameters(dependencies, runtimeSegment.palette.get(), paletteParameters);
    render::commands::resetSegmentRuntime(runtimeSegment);
    return true;
}

} // namespace lumalink
