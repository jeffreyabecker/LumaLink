#include "render/RenderPipeline.h"

#include <algorithm>

#include "render/DefaultEffect.h"

namespace PicoLED
{

RenderPipeline::RenderPipeline(OutputManager& outputManager, PaletteManager& paletteManager)
    : outputManager_(outputManager), paletteManager_(paletteManager)
{
}

bool RenderPipeline::begin()
{
    initialized_ = outputManager_.ready() && paletteManager_.ready();
    return initialized_;
}

bool RenderPipeline::ready() const
{
    return initialized_;
}

bool RenderPipeline::registerSegment(std::string_view segmentKey, std::string_view paletteId,
                                     Render::BaseEffectPtr effect)
{
    ManagedSegmentRenderer* renderer = findRenderer(segmentKey);
    if (renderer == nullptr)
    {
        renderers_.push_back(ManagedSegmentRenderer{
            .segmentKey = std::string(segmentKey),
        });
        renderer = &renderers_.back();
    }

    renderer->segmentKey = std::string(segmentKey);
    renderer->paletteId = std::string(paletteId);
    renderer->palette.reset();
    renderer->paletteVersion = 0;
    renderer->renderedFrames = 0;
    renderer->nextFrameDueAtMs = 0;
    renderer->effect = std::move(effect);
    ensureEffect(*renderer);
    renderer->effect->resetRuntimeState();
    refreshPalette(*renderer);
    return true;
}

bool RenderPipeline::unregisterSegment(std::string_view segmentKey)
{
    const auto originalSize = renderers_.size();
    renderers_.erase(std::remove_if(renderers_.begin(), renderers_.end(),
                                    [segmentKey](const ManagedSegmentRenderer& renderer)
                                    { return renderer.segmentKey == segmentKey; }),
                     renderers_.end());
    return renderers_.size() != originalSize;
}

void RenderPipeline::clearSegments()
{
    renderers_.clear();
    telemetry_.nextFrameDueAtMs = 0;
}

bool RenderPipeline::setSegmentPalette(std::string_view segmentKey, std::string_view paletteId)
{
    ManagedSegmentRenderer* renderer = findRenderer(segmentKey);
    if (renderer == nullptr)
    {
        return false;
    }

    renderer->paletteId = std::string(paletteId);
    renderer->palette.reset();
    renderer->paletteVersion = 0;
    refreshPalette(*renderer);
    return true;
}

bool RenderPipeline::setSegmentEffect(std::string_view segmentKey, Render::BaseEffectPtr effect)
{
    ManagedSegmentRenderer* renderer = findRenderer(segmentKey);
    if (renderer == nullptr)
    {
        return false;
    }

    renderer->effect = std::move(effect);
    ensureEffect(*renderer);
    renderer->effect->resetRuntimeState();
    renderer->renderedFrames = 0;
    renderer->nextFrameDueAtMs = 0;
    return true;
}

std::size_t RenderPipeline::rendererCount() const
{
    return renderers_.size();
}

RenderPipeline::ManagedSegmentRenderer* RenderPipeline::findRenderer(std::string_view segmentKey)
{
    for (ManagedSegmentRenderer& renderer : renderers_)
    {
        if (renderer.segmentKey == segmentKey)
        {
            return &renderer;
        }
    }

    return nullptr;
}

const RenderPipeline::ManagedSegmentRenderer* RenderPipeline::findRenderer(std::string_view segmentKey) const
{
    for (const ManagedSegmentRenderer& renderer : renderers_)
    {
        if (renderer.segmentKey == segmentKey)
        {
            return &renderer;
        }
    }

    return nullptr;
}

void RenderPipeline::ensureEffect(ManagedSegmentRenderer& renderer)
{
    if (renderer.effect == nullptr)
    {
        renderer.effect = std::make_unique<Render::DefaultEffect>();
    }
}

void RenderPipeline::refreshPalette(ManagedSegmentRenderer& renderer)
{
    if (!renderer.palette)
    {
        renderer.palette = paletteManager_.resolvePalette(renderer.paletteId);
        renderer.paletteVersion = paletteManager_.resolvedPaletteVersion();
    }
}

uint32_t RenderPipeline::rendererFrameIntervalMs(ManagedSegmentRenderer& renderer)
{
    ensureEffect(renderer);
    return std::max(renderer.effect->frameIntervalMs(), uint32_t{1});
}

void RenderPipeline::scheduleNextFrame(ManagedSegmentRenderer& renderer, const uint32_t nowMs,
                                       const uint32_t frameIntervalMs)
{
    if (renderer.nextFrameDueAtMs == 0)
    {
        renderer.nextFrameDueAtMs = nowMs + frameIntervalMs;
    }
    else
    {
        renderer.nextFrameDueAtMs += frameIntervalMs;
    }
}

bool RenderPipeline::loop(uint32_t nowMs)
{
    if (!initialized_ || renderers_.empty())
    {
        return false;
    }

    return renderDueFrame(nowMs);
}

RenderPipelineTelemetry RenderPipeline::telemetry() const
{
    return telemetry_;
}

bool RenderPipeline::renderDueFrame(uint32_t nowMs)
{
    (void)paletteManager_.refreshGeneratedPalettes();

    bool renderedAny = false;
    uint32_t nextFrameDueAtMs = 0;
    const uint64_t paletteVersion = paletteManager_.resolvedPaletteVersion();

    for (ManagedSegmentRenderer& renderer : renderers_)
    {
        const uint32_t frameIntervalMs = rendererFrameIntervalMs(renderer);
        if (renderer.nextFrameDueAtMs != 0 && nowMs < renderer.nextFrameDueAtMs)
        {
            nextFrameDueAtMs = nextFrameDueAtMs == 0 ? renderer.nextFrameDueAtMs
                                                     : std::min(nextFrameDueAtMs, renderer.nextFrameDueAtMs);
            continue;
        }

        if (!renderer.palette)
        {
            refreshPalette(renderer);
        }

        auto pixels = outputManager_.pixelsForSegment(renderer.segmentKey);
        if (!pixels.has_value() || !renderer.palette)
        {
            scheduleNextFrame(renderer, nowMs, frameIntervalMs);
            nextFrameDueAtMs = nextFrameDueAtMs == 0 ? renderer.nextFrameDueAtMs
                                                     : std::min(nextFrameDueAtMs, renderer.nextFrameDueAtMs);
            continue;
        }

        renderer.effect->render(*pixels, *renderer.palette, renderer.renderedFrames);
        ++renderer.renderedFrames;
        scheduleNextFrame(renderer, nowMs, frameIntervalMs);
        nextFrameDueAtMs =
            nextFrameDueAtMs == 0 ? renderer.nextFrameDueAtMs : std::min(nextFrameDueAtMs, renderer.nextFrameDueAtMs);
        renderedAny = true;
    }

    telemetry_.nextFrameDueAtMs = nextFrameDueAtMs;

    if (!renderedAny)
    {
        return false;
    }

    outputManager_.show();

    telemetry_.lastFrameStartedAtMs = nowMs;
    telemetry_.renderAppliedStateVersion = static_cast<uint32_t>(paletteVersion);
    ++telemetry_.renderedFramesTotal;

    return true;
}

} // namespace PicoLED