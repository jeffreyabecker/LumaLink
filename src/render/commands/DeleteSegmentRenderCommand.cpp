#include "render/RenderCommand.h"

#include <cstddef>

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool DeleteSegmentRenderCommand::applyTo(RenderPipelineState& state) const
{
    const auto runtimeSegmentIterator = state.runtimeSegments_.find(segmentKey);
    if (runtimeSegmentIterator == state.runtimeSegments_.end())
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
        state.pendingOutputShow_ = true;
    }

    state.runtimeSegments_.erase(runtimeSegmentIterator);
    if (state.logger_ != nullptr)
    {
        state.logger_->info("Deleted runtime segment: {}", segmentKey);
    }
    return true;
}

} // namespace lumalink
