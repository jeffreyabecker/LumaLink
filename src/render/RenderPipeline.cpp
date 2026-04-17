#include "render/RenderPipeline.h"

#include <functional>
#include <string>

#include "LumaLinkConfig.h"

namespace lumalink
{

namespace
{

std::string_view renderCommandTypeName(const RenderCommandType type)
{
    switch (type)
    {
        case RenderCommandType::AddOutput:
            return "AddOutput";
        case RenderCommandType::DeleteOutput:
            return "DeleteOutput";
        case RenderCommandType::AddSegment:
            return "AddSegment";
        case RenderCommandType::DeleteSegment:
            return "DeleteSegment";
        case RenderCommandType::SetGlobalLightState:
            return "SetGlobalLightState";
        case RenderCommandType::SetGlobalBrightness:
            return "SetGlobalBrightness";
        case RenderCommandType::SetSegmentEnabled:
            return "SetSegmentEnabled";
        case RenderCommandType::SetSegmentRenderMode:
            return "SetSegmentRenderMode";
        case RenderCommandType::SetSegmentPalette:
            return "SetSegmentPalette";
        case RenderCommandType::SetSegmentEffectStage:
            return "SetSegmentEffectStage";
        case RenderCommandType::DeleteSegmentEffectStage:
            return "DeleteSegmentEffectStage";
        case RenderCommandType::SetSegmentDisplay:
            return "SetSegmentDisplay";
    }
    return "Unknown";
}

} // namespace

RenderPipeline::RenderPipeline(ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue,
                               ICreateOutputBusses& outputFactory,
                               const IFindEffectRegistrations& effectManager,
                               const ICreatePalettes& paletteCatalogStore,
                               Logger& logger)
    : renderCommandQueue_(renderCommandQueue),
      dependencies_{outputFactory, effectManager, paletteCatalogStore, logger},
      commandQueueDrainer_(renderCommandQueue_,
                           [this](const RenderCommand& command) { return applyCommand(command); }),
      frameRenderer_(state_, [this]() { return showOutputs(); }, &dependencies_.logger)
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
    return state_.runtimeSegments_;
}

bool RenderPipeline::applyCommand(const RenderCommand& command)
{
    dependencies_.logger.trace("Applying render command: {}",
                               std::string(renderCommandTypeName(command.typeCode())));
    return command.applyTo(state_, dependencies_);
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
            dependencies_.logger.trace("Render output {} has no bus bound", std::string(key));
            continue;
        }
        if (!output.bus->isReadyToUpdate())
        {
            ++output.busySkipCount;
            if (output.busySkipCount == BusySkipWarningThreshold)
            {
                dependencies_.logger.warn("Render output is not ready to update: {}", std::string(key));
            }
            continue;
        }
        if (output.busySkipCount >= BusySkipWarningThreshold)
        {
            dependencies_.logger.info("Render output resumed after skipped updates: {} (skipped={})",
                                      std::string(key), output.busySkipCount);
        }
        if (!state_.globalLightEnabled_)
        {
            clearOutputPixels(output.bus->pixels());
        }
        dependencies_.logger.trace(
            "Showing render output {}: brightness={} pixelCount={} globalLightEnabled={}",
            std::string(key), state_.globalBrightness_, output.bus->pixels().size(),
            state_.globalLightEnabled_);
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

    if (state_.outputs_.empty() || (state_.runtimeSegments_.empty() && !state_.pendingOutputShow_))
    {
        if (!idleStatePublished_)
        {
            notifyPostRenderCallbacks();
            idleStatePublished_ = true;
        }
        (void)commandQueueDrainer_.drain();
        return false;
    }

    idleStatePublished_ = false;

    const bool rendered = frameRenderer_.renderDueFrame(tick);
    notifyPostRenderCallbacks();

    if (!commandQueueDrainer_.drain())
    {
        dependencies_.logger.trace("Render loop tick {} halted after command drain returned false", tick);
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
