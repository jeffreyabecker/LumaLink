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

            broadcastFrame(pipeline);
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

void RenderStreamModule::broadcastFrame(const RenderPipeline& pipeline)
{
    (void)pipeline;
}

} // namespace lumalink::render_stream
