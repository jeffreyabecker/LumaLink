#include "render/RenderFrameRenderer.h"

#include <utility>

namespace LumaLink
{

RenderFrameRenderer::RenderFrameRenderer(std::map<std::string, RenderSegmentState>& runtimeSegments,
                                         bool& pendingOutputShow, ShowOutputsFn showOutputs, HasOutputsFn hasOutputs)
    : runtimeSegments_(runtimeSegments), pendingOutputShow_(pendingOutputShow), showOutputs_(std::move(showOutputs)),
      hasOutputs_(std::move(hasOutputs))
{
}

bool RenderFrameRenderer::renderDueFrame(const uint32_t tickIndex)
{
    bool renderedAny = false;
    bool outputShowNeeded = pendingOutputShow_;
    lastOutputShowed_ = false;

    for (auto& [segmentKey, runtimeSegment] : runtimeSegments_)
    {
        (void)segmentKey;

        const RenderSegmentState::FrameRenderResult result = runtimeSegment.renderDueFrame(tickIndex);
        renderedAny = renderedAny || result.rendered;
        outputShowNeeded = outputShowNeeded || result.outputShowNeeded;
    }

    if (!renderedAny && !outputShowNeeded)
    {
        return false;
    }

    lastOutputShowed_ = showOutputs_();
    pendingOutputShow_ = false;
    return renderedAny || hasOutputs_();
}

} // namespace LumaLink
