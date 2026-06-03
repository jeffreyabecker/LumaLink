#include "modules/render_stream/firmware/RenderStreamModule.h"

#include "Logger.h"
#include "module/ServiceRegistry.h"
#include "render/RenderPipeline.h"

namespace lumalink::render_stream
{

RenderStreamModule::RenderStreamModule() : Module(ModuleName, false)
{
}

RenderStreamModule::~RenderStreamModule() = default;

bool RenderStreamModule::initialize(ServiceRegistry& services)
{
    (void)services;
    return true;
}

bool RenderStreamModule::configure(ServiceRegistry& services)
{
    (void)services;
    return true;
}

bool RenderStreamModule::start(ServiceRegistry& services)
{
    pipeline_ = services.find<RenderPipeline>(service_tags::RenderPipeline);
    if (pipeline_ == nullptr)
    {
        return false;
    }

    const bool registered = pipeline_->registerPostRenderCallback(
        std::string(ModuleName),
        [this](const RenderPipeline& pipeline)
        {
            if (shutdownRequested_)
            {
                return;
            }

            captureFrame(pipeline);
        });

    if (!registered)
    {
        pipeline_ = nullptr;
        return false;
    }

    return true;
}

void RenderStreamModule::shutdown(ServiceRegistry& services)
{
    (void)services;
    shutdownRequested_ = true;
}

void RenderStreamModule::captureFrame(const RenderPipeline& pipeline)
{
    const uint32_t tick = pipeline.currentTickIndex();

    CapturedFrame frame;
    frame.tick = tick;

    for (const auto& [key, runtimeSegment] : pipeline.runtimeSegments())
    {
        CapturedSegment segment;
        segment.key = key;
        segment.pixelCount = static_cast<uint32_t>(runtimeSegment.pixels.size());
        segment.pixels.assign(runtimeSegment.pixels.begin(), runtimeSegment.pixels.end());
        frame.segments.push_back(std::move(segment));
    }

    {
        std::lock_guard<std::mutex> lock(frameMutex_);
        capturedFrame_ = std::make_unique<CapturedFrame>(std::move(frame));
    }
}

std::unique_ptr<CapturedFrame> RenderStreamModule::takeCapturedFrame()
{
    std::lock_guard<std::mutex> lock(frameMutex_);
    return std::move(capturedFrame_);
}

} // namespace lumalink::render_stream
