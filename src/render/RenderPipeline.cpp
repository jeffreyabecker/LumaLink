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
                               const ICreateRenderingResources& renderingResources, Logger& logger)
    : renderCommandQueue_(renderCommandQueue)
{
    state_.renderingResources_ = &renderingResources;
    state_.logger_ = &logger;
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
    return state_.runtimeSegments_;
}

bool RenderPipeline::applyCommand(const RenderCommand& command)
{
    if (state_.logger_ != nullptr)
    {
        state_.logger_->trace("Applying render command: {}", std::string(command.getName()));
    }

    return command.applyTo(state_);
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
                   state_.frameTimingContext_.tickIndex, runtimeSegment.pixels.size());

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
    bool outputShowNeeded = state_.pendingOutputShow_;

    for (auto& [segmentKey, runtimeSegment] : state_.runtimeSegments_)
    {
        const RenderSegmentState::FrameRenderResult result = runtimeSegment.renderDueFrame(frameTimingContext);

        if constexpr (TraceRenderFrame)
        {
            if (result.rendered)
            {
                if (state_.logger_ != nullptr)
                {
                    state_.logger_->trace([&]() { return formatSegmentPixels(segmentKey, runtimeSegment); });
                }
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
    state_.pendingOutputShow_ = false;
    return renderedAny || !state_.outputs_.empty();
}

bool RenderPipeline::showOutputs()
{
    static constexpr uint32_t BusySkipWarningThreshold = 60;
    bool showedAny = false;

    for (auto& [key, output] : state_.outputs_)
    {
        if (output.bus == nullptr)
        {
            output.busySkipCount = 0;
            if (state_.logger_ != nullptr)
            {
                state_.logger_->trace("Render output {} has no bus bound", std::string(key));
            }
            continue;
        }
        if (!output.bus->isReadyToUpdate())
        {
            ++output.busySkipCount;
            if (output.busySkipCount == BusySkipWarningThreshold)
            {
                if (state_.logger_ != nullptr)
                {
                    state_.logger_->warn("Render output is not ready to update: {}", std::string(key));
                }
            }
            continue;
        }
        if (output.busySkipCount >= BusySkipWarningThreshold)
        {
            if (state_.logger_ != nullptr)
            {
                state_.logger_->info("Render output resumed after skipped updates: {} (skipped={})", std::string(key),
                                     output.busySkipCount);
            }
        }
        if (!state_.globalLightEnabled_)
        {
            clearOutputPixels(output.bus->pixels());
        }
        if (state_.logger_ != nullptr)
        {
            state_.logger_->trace("Showing render output {}: brightness={} pixelCount={} globalLightEnabled={}",
                                  std::string(key), state_.globalBrightness_, output.bus->pixels().size(),
                                  state_.globalLightEnabled_);
        }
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
    const uint32_t tick = pipelineTickIndex_++;
    state_.frameTimingContext_ = render::EffectRenderingContext{
        .renderSequence = tick,
        .tickIndex = tick,
        .tickDelta = 0U,
        .millisecondsPerTick = render::RenderTickPeriodMs,
    };

    if (state_.outputs_.empty() || (state_.runtimeSegments_.empty() && !state_.pendingOutputShow_))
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

    const bool rendered = renderDueFrame(state_.frameTimingContext_);
    notifyPostRenderCallbacks();

    if (!drainCommandQueue())
    {
        if (state_.logger_ != nullptr)
        {
            state_.logger_->trace("Render loop tick {} halted after command drain returned false", tick);
        }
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
