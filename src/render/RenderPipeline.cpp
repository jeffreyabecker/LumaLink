#include "render/RenderPipeline.h"

#include <format>
#include <functional>
#include <iterator>
#include <string>

#include "LumaLinkConfig.h"
#include "Logger.h"

namespace lumalink
{

RenderPipeline::RenderPipeline(ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue,
                               const ICreateRenderingResources& renderingResources, ILoggerFactory& loggerFactory)
    : RenderPipelineState(renderingResources, loggerFactory.createLogger("core.render-pipeline")),
      renderCommandQueue_(renderCommandQueue)
{
}

bool RenderPipeline::registerPostRenderCallback(std::string ownerKey, PostRenderCallback callback)
{
    if (ownerKey.empty() || !callback)
    {
        return false;
    }
    const auto existing = std::find_if(postRenderCallbacks_.begin(), postRenderCallbacks_.end(),
                                       [&ownerKey](const PostRenderCallbackRegistration& registration)
                                       { return registration.ownerKey == ownerKey; });
    if (existing != postRenderCallbacks_.end())
    {
        return false;
    }
    postRenderCallbacks_.push_back(PostRenderCallbackRegistration{std::move(ownerKey), std::move(callback)});
    return true;
}

const std::map<std::string, RenderSegmentState>& RenderPipeline::runtimeSegments() const
{
    return this->segments;
}

bool RenderPipeline::applyCommand(const RenderCommand& command)
{
    logger.log<LogLevel::Trace>("Applying render command: {}", std::string(command.getName()));

    return command.applyTo(*this);
}

bool RenderPipeline::drainCommandQueue()
{
    RenderCommandBatch commands;
    while (renderCommandQueue_.tryDequeue(commands))
    {
        for (RenderCommandPtr& command : commands)
        {
            if (command == nullptr || !applyCommand(*command))
            {
                return false;
            }

            command.reset();
        }

        commands.clear();
    }

    return true;
}

std::string RenderPipeline::formatSegmentPixels(const std::string_view segmentKey,
                                                const RenderSegmentState& runtimeSegment) const
{
    std::string formatted;
    formatted.reserve(segmentKey.size() + 64u + static_cast<std::size_t>(runtimeSegment.pixels.size()) * 21U);

    std::format_to(std::back_inserter(formatted), "Rendered segment {} tick={} pixelCount={} pixels=[", segmentKey,
                   frameTimingContext.tickIndex, runtimeSegment.pixels.size());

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

bool RenderPipeline::renderDueFrame(const render::EffectRenderingContext& frameTimingContext)
{
    bool renderedAny = false;
    bool outputShowNeeded = pendingOutputShow;

    for (auto& [segmentKey, runtimeSegment] : segments)
    {
        const RenderSegmentState::FrameRenderResult result = runtimeSegment.renderDueFrame(frameTimingContext);

        if constexpr (TraceRenderFrame)
        {
            if (result.rendered)
            {
                logger.logIf<LogLevel::Trace>([&]() { return formatSegmentPixels(segmentKey, runtimeSegment); });
            }
        }

        renderedAny = renderedAny || result.rendered;
        outputShowNeeded = outputShowNeeded || result.outputShowNeeded;
    }

    if (!renderedAny && !outputShowNeeded)
    {
        return false;
    }

    (void)showOutputs();
    pendingOutputShow = false;
    return renderedAny || !outputs.empty();
}

bool RenderPipeline::showOutputs()
{
    static constexpr uint32_t BusySkipWarningThreshold = 60;
    bool showedAny = false;

    for (auto& [key, output] : outputs)
    {
        if (output.bus == nullptr)
        {
            output.busySkipCount = 0;
            logger.log<LogLevel::Trace>("Render output {} has no bus bound", std::string(key));
            continue;
        }
        if (!output.bus->isReadyToUpdate())
        {
            ++output.busySkipCount;
            if (output.busySkipCount == BusySkipWarningThreshold)
            {
                logger.log<LogLevel::Warn>("Render output is not ready to update: {}", std::string(key));
            }
            continue;
        }
        if (output.busySkipCount >= BusySkipWarningThreshold)
        {
            logger.log<LogLevel::Info>("Render output resumed after skipped updates: {} (skipped={})", std::string(key),
                                       output.busySkipCount);
        }
        if (!globalLightEnabled)
        {
            clearOutputPixels(output.bus->pixels());
        }
        logger.log<LogLevel::Trace>("Showing render output {}: brightness={} pixelCount={} globalLightEnabled={}",
                                    std::string(key), globalBrightness, output.bus->pixels().size(),
                                    globalLightEnabled);
        output.bus->show();
        output.busySkipCount = 0;
        showedAny = true;
    }
    return showedAny;
}

void RenderPipeline::clearOutputPixels(lw::PixelView<lw::Color>& pixels) const
{
    for (std::size_t index = 0; index < pixels.size(); ++index)
    {
        pixels[index] = lw::Color{};
    }
}

bool RenderPipeline::loop()
{
    const uint32_t tick = pipelineTickIndex++;
    this->frameTimingContext = render::EffectRenderingContext{
        .renderSequence = tick,
        .tickIndex = tick,
        .tickDelta = 0U,
        .millisecondsPerTick = render::RenderTickPeriodMs,
    };

    if (outputs.empty() || (segments.empty() && !pendingOutputShow))
    {
        if (!idleStatePublished_)
        {
            notifyPostRenderCallbacks();
            idleStatePublished_ = true;
        }
        (void)drainCommandQueue();
        return false;
    }

    idleStatePublished_ = false;

    const bool rendered = renderDueFrame(frameTimingContext);
    notifyPostRenderCallbacks();

    if (!drainCommandQueue())
    {
        logger.log<LogLevel::Trace>("Render loop tick {} halted after command drain returned false", tick);
        return false;
    }

    return rendered;
}

void RenderPipeline::notifyPostRenderCallbacks() const
{
    for (const PostRenderCallbackRegistration& registration : postRenderCallbacks_)
    {
        if (!registration.callback)
        {
            continue;
        }
        registration.callback(*this);
    }
}

} // namespace lumalink
