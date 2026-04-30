#include "render/RenderCommand.h"

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool SetSegmentPaletteRenderCommand::applyTo(RenderPipelineState& state) const
{
    const auto iterator = state.segments.find(segmentKey);
    if (iterator == state.segments.end())
    {
        return false;
    }

    RenderSegmentState& runtimeSegment = iterator->second;
    state.logger.log<LogLevel::Debug>("Segment {} palette: source={} params={}", segmentKey, paletteSource,
                                      paletteParameters.size());

    runtimeSegment.palette = render::commands::resolvePalette(state, paletteSource);
    render::commands::applyPaletteParameters(state, runtimeSegment.palette.get(), paletteParameters);
    render::commands::resetSegmentRuntime(runtimeSegment);
    return true;
}

} // namespace lumalink
