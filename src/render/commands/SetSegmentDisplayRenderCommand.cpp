#include "render/RenderCommand.h"

#include <algorithm>
#include <string>

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool SetSegmentDisplayRenderCommand::applyTo(RenderPipelineState& state,
                                             RenderPipelineDependencies& dependencies) const
{
    const auto iterator = state.runtimeSegments_.find(segmentKey);
    if (iterator == state.runtimeSegments_.end())
    {
        return false;
    }

    RenderSegmentState& runtimeSegment = iterator->second;
    if (!runtimeSegment.enabled || runtimeSegment.renderMode != SegmentRenderMode::External ||
        runtimeSegment.pixels.size() == 0U)
    {
        dependencies.logger.trace("Ignored external display update for segment {}: enabled={} mode={} pixels={}",
                                  segmentKey, runtimeSegment.enabled,
                                  std::string(render::commands::renderModeName(runtimeSegment.renderMode)),
                                  runtimeSegment.pixels.size());
        return true;
    }

    lw::PixelView<lw::Color>& pixels = runtimeSegment.pixels;
    const std::size_t copyCount = std::min(colors.size(), static_cast<std::size_t>(pixels.size()));
    for (std::size_t index = 0; index < copyCount; ++index)
    {
        pixels[index] = colors[index];
    }

    for (std::size_t index = copyCount; index < pixels.size(); ++index)
    {
        pixels[index] = lw::Color{};
    }

    runtimeSegment.offPixelsCleared = false;
    state.pendingOutputShow_ = true;
    return true;
}

} // namespace lumalink
