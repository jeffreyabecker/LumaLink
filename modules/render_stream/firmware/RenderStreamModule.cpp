#include "modules/render_stream/firmware/RenderStreamModule.h"

#include <LumaLinkHttp.h>

#include <string>

#include "Tasks.h"
#include "module/ServiceRegistry.h"
#include "modules/http/firmware/ServiceTags.h"
#include "render/RenderPipeline.h"

#include <lumalink/http/handlers/IHttpHandler.h>
#include <lumalink/http/websocket/WebSocketUpgradeHandler.h>

namespace lumalink::render_stream
{

namespace
{

constexpr uint32_t PushTaskStackSize = 4096;
constexpr uint32_t PushTaskPriority = 1;

} // namespace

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
    auto& httpConfig =
        services.findRequired<lumalink::http::server::WebServerConfig>(lumalink::service_tags::HttpServerConfig);

    auto wsCallbacks = sessionManager_.makeCallbacks();

    httpConfig.add([](lumalink::http::core::HttpRequestContext& context) -> bool
                   { return lumalink::http::websocket::WebSocketUpgradeHandler::isWebSocketUpgradeCandidate(context); },
                   [this, wsCallbacks = std::move(wsCallbacks)](lumalink::http::core::HttpRequestContext& context)
                       -> std::unique_ptr<lumalink::http::handlers::IHttpHandler>
                   {
                       if (context.uriView().path() != "/ws/render-stream")
                       {
                           return nullptr;
                       }

                       struct WebSocketRequestHandler : public lumalink::http::handlers::IHttpHandler
                       {
                           lumalink::http::websocket::WebSocketCallbacks callbacks;
                           bool responseSent = false;

                           explicit WebSocketRequestHandler(lumalink::http::websocket::WebSocketCallbacks cb)
                               : callbacks(std::move(cb))
                           {
                           }

                           HandlerResult handleStep(lumalink::http::core::HttpRequestContext& ctx) override
                           {
                               if (responseSent)
                               {
                                   return nullptr;
                               }

                               responseSent = true;
                               lumalink::http::websocket::WebSocketUpgradeHandler upgradeHandler;
                               return upgradeHandler.handle(ctx, callbacks);
                           }

                           void handleBodyChunk(lumalink::http::core::HttpRequestContext&, const uint8_t*,
                                                std::size_t) override
                           {
                           }
                       };

                       return std::make_unique<WebSocketRequestHandler>(wsCallbacks);
                   });

    return true;
}

bool RenderStreamModule::start(ServiceRegistry& services)
{
    pipeline_ = services.find<RenderPipeline>(service_tags::RenderPipeline);
    if (pipeline_ == nullptr)
    {
        return false;
    }

    const bool registered = pipeline_->registerPostRenderCallback(std::string(ModuleName),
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

    tasks_ = services.find<Tasks>(service_tags::Tasks);
    if (tasks_ == nullptr)
    {
        return false;
    }

    if (!tasks_->registerTask(
            std::string(PushTaskName), std::string(PushTaskOwner), [this](TaskContext& taskContext)
            { pushLoop(taskContext); }, PushTaskStackSize, PushTaskPriority, KernelTaskCore::Core0))
    {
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

void RenderStreamModule::pushLoop(TaskContext& taskContext)
{
    while (!taskContext.stopRequested() && !shutdownRequested_)
    {
        auto frame = takeCapturedFrame();

        if (frame != nullptr && sessionManager_.hasClients())
        {
            sessionManager_.broadcastFrame(*frame);
        }

        taskContext.yield();
    }
}

} // namespace lumalink::render_stream
