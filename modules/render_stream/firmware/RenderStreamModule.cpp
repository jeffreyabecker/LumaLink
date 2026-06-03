#include "modules/render_stream/firmware/RenderStreamModule.h"

#include <LumaLinkHttp.h>
#include <LumaLinkJson.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "Logger.h"
#include "Tasks.h"
#include "module/ServiceRegistry.h"
#include "modules/http/firmware/ServiceTags.h"
#include "render/RenderPipeline.h"

#include <lumalink/http/websocket/WebSocketCallbacks.h>
#include <lumalink/http/websocket/WebSocketContext.h>
#include <lumalink/http/websocket/WebSocketUpgradeHandler.h>

namespace lumalink::render_stream
{

namespace
{

constexpr uint32_t PushTaskStackSize = 4096;
constexpr uint32_t PushTaskPriority = 1;

std::string serializeFrame(const CapturedFrame& frame)
{
    JsonDocument doc;
    lumalink::json::serialize<CapturedFrameSpec>(frame, doc);

    std::string json;
    serializeJson(doc, json);
    return json;
}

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
    auto& httpConfig = services.findRequired<lumalink::http::server::WebServerConfig>(
        lumalink::service_tags::HttpServerConfig);

    lumalink::http::websocket::WebSocketCallbacks wsCallbacks{
        .onOpen =
            [this](lumalink::http::websocket::WebSocketContext& session)
        { addSession(session); },
        .onText = nullptr,
        .onBinary = nullptr,
        .onClose =
            [this](lumalink::http::websocket::WebSocketContext& session, std::uint16_t, std::string_view)
        { removeSession(session); },
        .onError = nullptr,
    };

    httpConfig.add(
        [](lumalink::http::core::HttpRequestContext& context) -> bool
        { return lumalink::http::websocket::WebSocketUpgradeHandler::isWebSocketUpgradeCandidate(context); },
        [this, wsCallbacks = std::move(wsCallbacks)](
            lumalink::http::core::HttpRequestContext& context) -> lumalink::http::handlers::HandlerResult
        {
            if (context.uriView().path() != "/ws/render-stream")
            {
                return nullptr;
            }

            lumalink::http::websocket::WebSocketUpgradeHandler upgradeHandler;
            return upgradeHandler.handle(context, wsCallbacks);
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

    tasks_ = services.find<Tasks>(service_tags::Tasks);
    if (tasks_ == nullptr)
    {
        return false;
    }

    if (!tasks_->registerTask(std::string(PushTaskName), std::string(PushTaskOwner),
                              [this](TaskContext& taskContext) { pushLoop(taskContext); }, PushTaskStackSize,
                              PushTaskPriority, KernelTaskCore::Core0))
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

void RenderStreamModule::addSession(lumalink::http::websocket::WebSocketContext& session)
{
    std::lock_guard<std::mutex> lock(sessionsMutex_);
    wsSessions_.push_back(&session);
}

void RenderStreamModule::removeSession(lumalink::http::websocket::WebSocketContext& session)
{
    std::lock_guard<std::mutex> lock(sessionsMutex_);
    wsSessions_.erase(std::remove(wsSessions_.begin(), wsSessions_.end(), &session), wsSessions_.end());
}

void RenderStreamModule::pushLoop(TaskContext& taskContext)
{
    while (!taskContext.stopRequested() && !shutdownRequested_)
    {
        auto frame = takeCapturedFrame();

        if (frame != nullptr)
        {
            std::vector<lumalink::http::websocket::WebSocketContext*> sessions;
            {
                std::lock_guard<std::mutex> lock(sessionsMutex_);
                sessions = wsSessions_;
            }

            if (!sessions.empty())
            {
                std::string payload = serializeFrame(*frame);

                for (auto* session : sessions)
                {
                    if (session->isOpen())
                    {
                        session->sendText(payload);
                    }
                }
            }
        }

        taskContext.yield();
    }
}

} // namespace lumalink::render_stream
