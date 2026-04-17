#include "render/RenderFrameRenderer.h"

#include <format>
#include <iterator>
#include <string>
#include <utility>

#include "LumaLinkConfig.h"
#include "Logger.h"

namespace lumalink
{

namespace
{

std::string formatSegmentPixels(const std::string_view segmentKey, const uint32_t tickIndex,
                                const RenderSegmentState& runtimeSegment)
{
    std::string formatted;
    formatted.reserve(segmentKey.size() + 64u + static_cast<std::size_t>(runtimeSegment.pixels.size()) * 21U);

    std::format_to(std::back_inserter(formatted), "Rendered segment {} tick={} pixelCount={} pixels=[", segmentKey,
                   tickIndex, runtimeSegment.pixels.size());

    for (std::size_t index = 0; index < runtimeSegment.pixels.size(); ++index)
    {
        if (index != 0U)
        {
            formatted += ' ';
        }

        const lw::Color& pixel = runtimeSegment.pixels[index];
        std::format_to(std::back_inserter(formatted), "{:04X}{:04X}{:04X}{:04X}{:04X}",
                   static_cast<unsigned>(pixel['R']), static_cast<unsigned>(pixel['G']),
                       static_cast<unsigned>(pixel['B']), static_cast<unsigned>(pixel['C']),
                       static_cast<unsigned>(pixel['W']));
    }

    formatted += ']';

    return formatted;
}

} // namespace

RenderFrameRenderer::RenderFrameRenderer(RenderPipelineState& state, ShowOutputsFn showOutputs, Logger* logger)
        : state_(state), showOutputs_(std::move(showOutputs)), logger_(logger)
{
}

bool RenderFrameRenderer::renderDueFrame(const uint32_t tickIndex)
{
    bool renderedAny = false;
    bool outputShowNeeded = state_.pendingOutputShow_;
    lastOutputShowed_ = false;

    for (auto& [segmentKey, runtimeSegment] : state_.runtimeSegments_)
    {
        const RenderSegmentState::FrameRenderResult result = runtimeSegment.renderDueFrame(tickIndex);

        if constexpr (TraceRenderFrame)
        {
            if (logger_ != nullptr && result.rendered)
            {
                logger_->trace([&]() { return formatSegmentPixels(segmentKey, tickIndex, runtimeSegment); });
            }
        }

        renderedAny = renderedAny || result.rendered;
        outputShowNeeded = outputShowNeeded || result.outputShowNeeded;
    }

    if (!renderedAny && !outputShowNeeded)
    {
        return false;
    }

    lastOutputShowed_ = showOutputs_();
    state_.pendingOutputShow_ = false;
    return renderedAny || !state_.outputs_.empty();
}

} // namespace lumalink
