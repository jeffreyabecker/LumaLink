#include "render/RenderFrameRenderer.h"

#include <utility>

namespace PicoLED
{

RenderFrameRenderer::RenderFrameRenderer(std::map<std::string, RenderSegmentState>& runtimeSegments,
                                         bool& pendingOutputShow, const uint32_t cadenceQuantumMs,
                                         ShowOutputsFn showOutputs, HasOutputsFn hasOutputs)
    : runtimeSegments_(runtimeSegments), pendingOutputShow_(pendingOutputShow), cadenceQuantumMs_(cadenceQuantumMs),
      showOutputs_(std::move(showOutputs)), hasOutputs_(std::move(hasOutputs))
{
}

bool RenderFrameRenderer::renderDueFrame(const uint32_t cadenceIndex)
{
    bool renderedAny = false;
    bool outputShowNeeded = pendingOutputShow_;

    for (auto& [segmentKey, runtimeSegment] : runtimeSegments_)
    {
        (void)segmentKey;

        const RenderSegmentState::FrameRenderResult result =
            runtimeSegment.renderDueFrame(cadenceIndex, cadenceQuantumMs_);
        renderedAny = renderedAny || result.rendered;
        outputShowNeeded = outputShowNeeded || result.outputShowNeeded;
    }

    if (!renderedAny && !outputShowNeeded)
    {
        return false;
    }

    (void)showOutputs_();
    pendingOutputShow_ = false;
    return renderedAny || hasOutputs_();
}

} // namespace PicoLED
