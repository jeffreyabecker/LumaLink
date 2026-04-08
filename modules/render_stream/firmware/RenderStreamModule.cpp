#include "modules/render_stream/firmware/RenderStreamModule.h"

#include <ArduinoJson.h>
#include <LumaLinkHttp.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <string_view>
#include <thread>

#include <lumalink/http/websocket/WebSocketContext.h>

#include "LumaLinkBuild.h"

#include "modules/render_stream/firmware/RenderStreamJsonSpecs.h"
#include "observability/Logger.h"
#include "render/RenderPipeline.h"

#if LUMALINK_PLATFORM_ARDUINO
#include <FreeRTOS.h>
#include <task.h>
#endif

namespace lumalink
{

namespace
{

constexpr uint16_t RenderStreamModuleRank = 11;
constexpr std::string_view RenderStreamPath = "/api/ws/render-state";
constexpr std::string_view RenderStreamTaskName = "render-stream.broadcast";
constexpr std::string_view RenderStreamTaskOwner = "render-stream";
constexpr uint32_t RenderStreamTaskStackSize = 4096;
constexpr uint32_t RenderStreamTaskPriority = 2;

void pauseBroadcastLoop()
{
#if LUMALINK_PLATFORM_ARDUINO
    vTaskDelay(pdMS_TO_TICKS(10));
#elif LUMALINK_PLATFORM_NATIVE
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
#endif
}

[[nodiscard]] uint64_t packRgb16(const lw::Color& color)
{
    return (static_cast<uint64_t>(color['R']) << 32U) | (static_cast<uint64_t>(color['G']) << 16U) |
           static_cast<uint64_t>(color['B']);
}

[[nodiscard]] std::string toRenderModeName(const SegmentRenderMode renderMode)
{
    switch (renderMode)
    {
        case SegmentRenderMode::Effect:
            return "effect";

        case SegmentRenderMode::External:
            return "external";

        case SegmentRenderMode::Off:
            return "off";
    }

    return "effect";
}

} // namespace

RenderStreamModule::RenderStreamModule() : Module(ModuleName, RenderStreamModuleRank, false)
{
}

RenderStreamModule::~RenderStreamModule() = default;

bool RenderStreamModule::initialize(ServiceRegistry& services)
{
    httpConfig_ = services.find<lumalink::http::server::WebServerConfig>(ServiceRegistry::HttpServerConfigServiceTag);
    renderPipeline_ = services.find<RenderPipeline>(ServiceRegistry::RenderPipelineServiceTag);
    tasks_ = services.find<Tasks>(ServiceRegistry::TasksServiceTag);
    logger_ = services.find<Logger>(ServiceRegistry::LoggerServiceTag);
    return true;
}

bool RenderStreamModule::configure(ServiceRegistry& services)
{
    if (httpConfig_ == nullptr)
    {
        httpConfig_ =
            services.find<lumalink::http::server::WebServerConfig>(ServiceRegistry::HttpServerConfigServiceTag);
    }

    if (renderPipeline_ == nullptr)
    {
        renderPipeline_ = services.find<RenderPipeline>(ServiceRegistry::RenderPipelineServiceTag);
    }

    if (!registerRoutes())
    {
        return false;
    }

    if (!registerRenderCallback())
    {
        return false;
    }

    return true;
}

bool RenderStreamModule::start(ServiceRegistry& services)
{
    if (tasks_ == nullptr)
    {
        tasks_ = services.find<Tasks>(ServiceRegistry::TasksServiceTag);
    }

    return registerTasks();
}

void RenderStreamModule::shutdown(ServiceRegistry&)
{
}

bool RenderStreamModule::registerRoutes()
{
    if (routesRegistered_)
    {
        return true;
    }

    if (httpConfig_ == nullptr)
    {
        return false;
    }

    static lumalink::http::websocket::WebSocketUpgradeHandler upgradeHandler;

    const lumalink::http::handlers::GetRequest::InvocationWithoutParams websocketHandler =
        [this](
            lumalink::http::core::HttpRequestContext& context) -> lumalink::http::handlers::IHttpHandler::HandlerResult
    {
        if (!lumalink::http::websocket::WebSocketUpgradeHandler::isWebSocketUpgradeCandidate(context))
        {
            return lumalink::http::handlers::HandlerResult::responseResult(
                lumalink::http::response::StringResponse::create(lumalink::http::core::HttpStatus::BadRequest(),
                                                                 std::string_view{"text/plain"},
                                                                 std::string_view{"WebSocket upgrade required"}));
        }

        lumalink::http::websocket::WebSocketCallbacks callbacks;
        callbacks.onOpen = [this](lumalink::http::websocket::WebSocketContext& ws) { sessions_.push_back(&ws); };

        callbacks.onClose = [this](lumalink::http::websocket::WebSocketContext& ws, uint16_t, std::string_view)
        {
            const auto it = std::remove(sessions_.begin(), sessions_.end(), &ws);
            sessions_.erase(it, sessions_.end());
        };

        callbacks.onError = [this](lumalink::http::websocket::WebSocketContext& ws, std::string_view)
        {
            const auto it = std::remove(sessions_.begin(), sessions_.end(), &ws);
            sessions_.erase(it, sessions_.end());
        };

        callbacks.onText = [](lumalink::http::websocket::WebSocketContext&, std::string_view) {};

        callbacks.onBinary = [](lumalink::http::websocket::WebSocketContext&, std::span<const uint8_t>) {};

        return upgradeHandler.handle(context, callbacks);
    };

    httpConfig_->on<lumalink::http::handlers::GetRequest>(RenderStreamPath.data(), websocketHandler);

    routesRegistered_ = true;
    return true;
}

bool RenderStreamModule::registerTasks()
{
    if (taskRegistered_)
    {
        return true;
    }

    if (tasks_ == nullptr)
    {
        return false;
    }

    const bool registered = tasks_->registerTask(
        std::string(RenderStreamTaskName), std::string(RenderStreamTaskOwner),
        [this](TaskContext& taskContext)
        {
            while (!taskContext.stopRequested())
            {
                broadcastLoop();
                pauseBroadcastLoop();
            }
        },
        RenderStreamTaskStackSize, RenderStreamTaskPriority, KernelTaskCore::Core0);

    taskRegistered_ = registered;
    return registered;
}

bool RenderStreamModule::registerRenderCallback()
{
    if (callbackRegistered_)
    {
        return true;
    }

    if (renderPipeline_ == nullptr)
    {
        return false;
    }

    callbackRegistered_ = renderPipeline_->registerPostRenderCallback(
        std::string(ModuleName), [this](const RenderPipeline& pipeline) { captureSnapshot(pipeline); });
    return callbackRegistered_;
}

void RenderStreamModule::captureSnapshot(const RenderPipeline& pipeline)
{
    SnapshotState nextState;
    nextState.segments.reserve(pipeline.runtimeSegments().size());

    for (const auto& [segmentKey, segment] : pipeline.runtimeSegments())
    {
        SegmentSnapshot snapshot(std::string(segmentKey), segment.nextEligibleFrameIndex);
        snapshot.enabled = segment.enabled;
        snapshot.renderMode = toRenderModeName(segment.renderMode);

        snapshot.outputKeys.reserve(segment.outputKeys.size());
        for (const std::string_view outputKey : segment.outputKeys)
        {
            snapshot.outputKeys.emplace_back(outputKey);
        }

        snapshot.pixels.reserve(segment.pixels.size());

        for (size_t index = 0; index < segment.pixels.size(); ++index)
        {
            const lw::Color& pixel = segment.pixels[index];
            snapshot.pixels.push_back(packRgb16(pixel));
        }

        nextState.segments.push_back(std::move(snapshot));
    }

    nextState.sequence = snapshot_.sequence + 1U;
    snapshot_ = std::move(nextState);
}

void RenderStreamModule::broadcastLoop()
{
    SnapshotState currentSnapshot;
    if (snapshot_.sequence == 0 || snapshot_.sequence == lastBroadcastSequence_)
    {
        return;
    }

    currentSnapshot = snapshot_;

    std::vector<lumalink::http::websocket::WebSocketContext*> sessions;
    sessions = sessions_;

    if (sessions.empty())
    {
        lastBroadcastSequence_ = currentSnapshot.sequence;
        return;
    }

    const std::vector<uint8_t> payload = snapshotToMsgPack(currentSnapshot.sequence, currentSnapshot.segments);
    if (payload.empty())
    {
        return;
    }

    for (lumalink::http::websocket::WebSocketContext* session : sessions)
    {
        if (session == nullptr || !session->isOpen())
        {
            continue;
        }

        (void)session->sendBinary(std::span<const uint8_t>(payload.data(), payload.size()));
    }

    lastBroadcastSequence_ = currentSnapshot.sequence;
}

std::vector<uint8_t> RenderStreamModule::snapshotToMsgPack(uint64_t sequence,
                                                           const std::vector<SegmentSnapshot>& segments) const
{
    render_stream_json::RenderSnapshotEnvelope envelope;
    envelope.type = "render.snapshot";
    envelope.sequence = sequence;
    envelope.segments.reserve(segments.size());

    std::vector<JsonDocument> pixelDocuments;
    pixelDocuments.reserve(segments.size());

    for (size_t segmentIndex = 0; segmentIndex < segments.size(); ++segmentIndex)
    {
        const SegmentSnapshot& segment = segments[segmentIndex];
        const auto* pixelsData = reinterpret_cast<const uint8_t*>(segment.pixels.data());
        const size_t pixelsBytes = segment.pixels.size() * sizeof(uint64_t);
        pixelDocuments.emplace_back();
        pixelDocuments.back().set(MsgPackBinary(pixelsData, pixelsBytes));

        envelope.segments.push_back(render_stream_json::RenderSnapshotSegment{
            .segmentKey = segment.segmentKey,
            .enabled = segment.enabled,
            .renderMode = segment.renderMode,
            .nextEligibleFrameIndex = segment.nextEligibleFrameIndex,
            .outputKeys = segment.outputKeys,
            .pixels = pixelDocuments.back().as<JsonVariantConst>(),
        });
    }

    JsonDocument document;
    const auto encoded = lumalink::json::serialize<render_stream_json::RenderSnapshotEnvelopeSpec>(envelope, document);
    if (!encoded.has_value())
    {
        return {};
    }

    const size_t bytesNeeded = measureMsgPack(document.as<JsonVariantConst>());
    std::vector<uint8_t> payload(bytesNeeded);
    if (bytesNeeded == 0U)
    {
        return payload;
    }

    const size_t bytesWritten = serializeMsgPack(document.as<JsonVariantConst>(), payload.data(), payload.size());
    if (bytesWritten != payload.size())
    {
        payload.resize(bytesWritten);
    }

    return payload;
}

} // namespace lumalink
