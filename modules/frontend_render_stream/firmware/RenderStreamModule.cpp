#include "modules/frontend_render_stream/firmware/RenderStreamModule.h"

#include <ArduinoJson.h>
#include <LumaLinkHttp.h>
#include "modules/http/firmware/ServiceTags.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <string_view>
#include <thread>

#include <lumalink/http/websocket/WebSocketContext.h>

#include "LumaLinkBuild.h"

#include "Logger.h"
#include "render/RenderPipeline.h"

#if LUMALINK_PLATFORM_ARDUINO
#include <FreeRTOS.h>
#include <task.h>
#endif

namespace lumalink
{

namespace
{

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

bool shouldBroadcastSnapshot(const render_stream::SnapshotState& snapshot, const uint64_t removedSegmentSequence)
{
    if (removedSegmentSequence == snapshot.sequence)
    {
        return true;
    }

    for (const auto& [segmentKey, segment] : snapshot.segments)
    {
        (void)segmentKey;
        if (segment.sequence == snapshot.sequence)
        {
            return true;
        }
    }

    return false;
}

} // namespace

RenderStreamModule::RenderStreamModule(Logger logger) : Module(ModuleName, false), logger_(std::move(logger))
{
}

RenderStreamModule::~RenderStreamModule() = default;

bool RenderStreamModule::initialize(ServiceRegistry& services)
{
    captureDependencies(services);
    return true;
}

bool RenderStreamModule::configure(ServiceRegistry& services)
{
    captureDependencies(services);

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
    captureDependencies(services);

    if (!registerRenderCallback())
    {
        return false;
    }

    return registerTasks();
}

void RenderStreamModule::shutdown(ServiceRegistry&)
{
}

void RenderStreamModule::captureDependencies(ServiceRegistry& services)
{
    if (httpConfig_ == nullptr)
    {
        httpConfig_ =
            services.find<lumalink::http::server::WebServerConfig>(service_tags::HttpServerConfig);
    }

    if (renderPipeline_ == nullptr)
    {
        renderPipeline_ = services.find<RenderPipeline>(service_tags::RenderPipeline);
    }

    if (tasks_ == nullptr)
    {
        tasks_ = services.find<Tasks>(service_tags::Tasks);
    }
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
        callbacks.onOpen = [this](lumalink::http::websocket::WebSocketContext& ws)
        {
            sessions_.push_back(&ws);
            pendingInitialSnapshotSessions_.push_back(&ws);
        };

        callbacks.onClose = [this](lumalink::http::websocket::WebSocketContext& ws, uint16_t, std::string_view)
        {
            const auto it = std::remove(sessions_.begin(), sessions_.end(), &ws);
            sessions_.erase(it, sessions_.end());

            const auto pendingIt = std::remove(pendingInitialSnapshotSessions_.begin(),
                                               pendingInitialSnapshotSessions_.end(),
                                               &ws);
            pendingInitialSnapshotSessions_.erase(pendingIt, pendingInitialSnapshotSessions_.end());
        };

        callbacks.onError = [this](lumalink::http::websocket::WebSocketContext& ws, std::string_view)
        {
            const auto it = std::remove(sessions_.begin(), sessions_.end(), &ws);
            sessions_.erase(it, sessions_.end());

            const auto pendingIt = std::remove(pendingInitialSnapshotSessions_.begin(),
                                               pendingInitialSnapshotSessions_.end(),
                                               &ws);
            pendingInitialSnapshotSessions_.erase(pendingIt, pendingInitialSnapshotSessions_.end());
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
    snapshot_.sequence += 1U;
    const uint64_t snapshotSequence = snapshot_.sequence;
    lastRemovedSegmentSequence_ = 0;

    std::map<std::string, render_stream::SegmentSnapshot, std::less<>>& segments = snapshot_.segments;

    std::vector<std::string> missingSegmentKeys;
    missingSegmentKeys.reserve(segments.size());
    for (const auto& [segmentKey, _] : segments)
    {
        missingSegmentKeys.push_back(segmentKey);
    }

    for (const auto& [segmentKey, segment] : pipeline.runtimeSegments())
    {
        auto [segmentIterator, inserted] = segments.try_emplace(std::string(segmentKey));
        render_stream::SegmentSnapshot& snapshot = segmentIterator->second;

        if (inserted)
        {
            snapshot.sequence = snapshotSequence;
        }

        const auto missingKeyIterator = std::find(missingSegmentKeys.begin(), missingSegmentKeys.end(), segmentKey);
        if (missingKeyIterator != missingSegmentKeys.end())
        {
            missingSegmentKeys.erase(missingKeyIterator);
        }

        if (snapshot.enabled != segment.enabled)
        {
            snapshot.enabled = segment.enabled;
        }

        bool pixelsChanged = inserted;

        if (snapshot.pixels.size() != segment.pixels.size())
        {
            snapshot.pixels.resize(segment.pixels.size());
            pixelsChanged = true;
        }

        for (size_t index = 0; index < segment.pixels.size(); ++index)
        {
            const lw::Color& pixel = segment.pixels[index];
            if (!(snapshot.pixels[index] == pixel))
            {
                snapshot.pixels[index] = pixel;
                pixelsChanged = true;
            }
        }

        if (pixelsChanged)
        {
            snapshot.sequence = snapshotSequence;
        }
    }

    for (const std::string& missingSegmentKey : missingSegmentKeys)
    {
        segments.erase(missingSegmentKey);
        lastRemovedSegmentSequence_ = snapshotSequence;
    }
}

void RenderStreamModule::broadcastLoop()
{
    render_stream::SnapshotState currentSnapshot;
    if (snapshot_.sequence == 0)
    {
        return;
    }

    if (snapshot_.sequence == lastBroadcastSequence_)
    {
        return;
    }

    currentSnapshot = snapshot_;

    std::vector<lumalink::http::websocket::WebSocketContext*> sessions = sessions_;
    std::vector<lumalink::http::websocket::WebSocketContext*> pendingSessions = pendingInitialSnapshotSessions_;

    const bool shouldBroadcastToAll = shouldBroadcastSnapshot(currentSnapshot, lastRemovedSegmentSequence_);
    if (!shouldBroadcastToAll && pendingSessions.empty())
    {
        lastBroadcastSequence_ = currentSnapshot.sequence;
        return;
    }

    if (sessions.empty())
    {
        lastBroadcastSequence_ = currentSnapshot.sequence;
        return;
    }

    const std::vector<uint8_t> payload = snapshotToMsgPack(currentSnapshot);
    if (payload.empty())
    {
        return;
    }

    const std::vector<lumalink::http::websocket::WebSocketContext*>& recipients =
        shouldBroadcastToAll ? sessions : pendingSessions;

    for (lumalink::http::websocket::WebSocketContext* session : recipients)
    {
        if (session == nullptr || !session->isOpen())
        {
            continue;
        }

        (void)session->sendBinary(std::span<const uint8_t>(payload.data(), payload.size()));
    }

    lastBroadcastSequence_ = currentSnapshot.sequence;

    if (shouldBroadcastToAll)
    {
        pendingInitialSnapshotSessions_.clear();
        return;
    }

    const auto pendingIt = std::remove_if(
        pendingInitialSnapshotSessions_.begin(), pendingInitialSnapshotSessions_.end(),
        [&pendingSessions](lumalink::http::websocket::WebSocketContext* session)
        {
            return std::find(pendingSessions.begin(), pendingSessions.end(), session) != pendingSessions.end();
        });
    pendingInitialSnapshotSessions_.erase(pendingIt, pendingInitialSnapshotSessions_.end());
}

std::vector<uint8_t> RenderStreamModule::snapshotToMsgPack(const render_stream::SnapshotState& snapshot) const
{
    JsonDocument document;
    const auto encoded = lumalink::json::serialize<render_stream::SnapshotStateSpec>(snapshot, document);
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
