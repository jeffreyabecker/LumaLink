#include "render/RenderCommand.h"

#include <cstddef>

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool DeleteSegmentRenderCommand::applyTo(RenderPipelineState& state) const
{
    const auto runtimeSegmentIterator = state.segments.find(segmentKey);
    if (runtimeSegmentIterator == state.segments.end())
    {
        return false;
    }

    if (runtimeSegmentIterator->second.pixels.size() != 0U)
    {
        lw::PixelView<lw::Color>& pixels = runtimeSegmentIterator->second.pixels;
        for (std::size_t index = 0; index < pixels.size(); ++index)
        {
            pixels[index] = lw::Color{};
        }
        state.pendingOutputShow = true;
    }

    state.segments.erase(runtimeSegmentIterator);
    state.logger.log<LogLevel::Info>("Deleted runtime segment: {}", segmentKey);
    return true;
}

} // namespace lumalink
