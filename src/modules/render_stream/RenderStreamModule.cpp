#include "modules/render_stream/RenderStreamModule.h"

#include <HttpServerAdvanced.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <sstream>
#include <string_view>
#include <thread>

#include <websocket/WebSocketCallbacks.h>
#include <websocket/WebSocketUpgradeHandler.h>

#include "PicoLedBuild.h"

#include "observability/Logger.h"
#include "platform/IHttpServer.h"
#include "render/RenderPipeline.h"

#if PICOLED_PLATFORM_ARDUINO
#include <task.h>
#endif

namespace PicoLED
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
#if PICOLED_PLATFORM_ARDUINO
    vTaskDelay(pdMS_TO_TICKS(10));
#elif PICOLED_PLATFORM_NATIVE
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
#endif
}

void appendJsonEscaped(std::string& out, std::string_view value)
{
    for (const char ch : value)
    {
        switch (ch)
        {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\b':
                out += "\\b";
                break;
            case '\f':
                out += "\\f";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                out.push_back(ch);
                break;
        }
    }
}

} // namespace

RenderStreamModule::RenderStreamModule() : Module(ModuleName, RenderStreamModuleRank, false)
{
}

RenderStreamModule::~RenderStreamModule() = default;

bool RenderStreamModule::initialize(ServiceRegistry& services)
{
    httpConfig_ = services.find<HttpServerConfig>(ServiceRegistry::HttpServerConfigServiceTag);
    renderPipeline_ = services.find<RenderPipeline>(ServiceRegistry::RenderPipelineServiceTag);
    tasks_ = services.find<Tasks>(ServiceRegistry::TasksServiceTag);
    logger_ = services.find<Logger>(ServiceRegistry::LoggerServiceTag);
    return true;
}

bool RenderStreamModule::configure(ServiceRegistry& services)
{
    if (httpConfig_ == nullptr)
    {
        httpConfig_ = services.find<HttpServerConfig>(ServiceRegistry::HttpServerConfigServiceTag);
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

    static HttpServerAdvanced::WebSocketUpgradeHandler upgradeHandler;

    const HttpServerAdvanced::GetRequest::InvocationWithoutParams websocketHandler =
        [this](HttpServerAdvanced::HttpContext& context) -> HttpServerAdvanced::IHttpHandler::HandlerResult
    {
        if (!HttpServerAdvanced::WebSocketUpgradeHandler::isWebSocketUpgradeCandidate(context))
        {
            return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
                HttpServerAdvanced::HttpStatus::BadRequest(), std::string_view{"text/plain"},
                std::string_view{"WebSocket upgrade required"}));
        }

        HttpServerAdvanced::WebSocketCallbacks callbacks;
        callbacks.onOpen = [this](HttpServerAdvanced::WebSocketContext& ws) { sessions_.push_back(&ws); };

        callbacks.onClose = [this](HttpServerAdvanced::WebSocketContext& ws, uint16_t, std::string_view)
        {
            const auto it = std::remove(sessions_.begin(), sessions_.end(), &ws);
            sessions_.erase(it, sessions_.end());
        };

        callbacks.onError = [this](HttpServerAdvanced::WebSocketContext& ws, std::string_view)
        {
            const auto it = std::remove(sessions_.begin(), sessions_.end(), &ws);
            sessions_.erase(it, sessions_.end());
        };

        callbacks.onText = [](HttpServerAdvanced::WebSocketContext&, std::string_view) {};

        callbacks.onBinary = [](HttpServerAdvanced::WebSocketContext&, std::span<const uint8_t>) {};

        return upgradeHandler.handle(context, callbacks);
    };

    httpConfig_->on<HttpServerAdvanced::GetRequest>(RenderStreamPath.data(), websocketHandler);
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
        [this](std::stop_token stopToken)
        {
            while (!stopToken.stop_requested())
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
        SegmentSnapshot snapshot;
        snapshot.segmentKey = segmentKey;
        snapshot.nextEligibleFrameIndex = segment.nextEligibleFrameIndex;
        snapshot.rgb16.reserve(segment.pixels.size() * 3U);

        for (size_t index = 0; index < segment.pixels.size(); ++index)
        {
            const Color& pixel = segment.pixels[index];
            snapshot.rgb16.push_back(pixel['R']);
            snapshot.rgb16.push_back(pixel['G']);
            snapshot.rgb16.push_back(pixel['B']);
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

    std::vector<HttpServerAdvanced::WebSocketContext*> sessions;
    sessions = sessions_;

    if (sessions.empty())
    {
        lastBroadcastSequence_ = currentSnapshot.sequence;
        return;
    }

    const std::string payload = snapshotToJson(currentSnapshot.sequence, currentSnapshot.segments);

    for (HttpServerAdvanced::WebSocketContext* session : sessions)
    {
        if (session == nullptr || !session->isOpen())
        {
            continue;
        }

        (void)session->sendText(payload);
    }

    lastBroadcastSequence_ = currentSnapshot.sequence;
}

std::string RenderStreamModule::snapshotToJson(uint64_t sequence, const std::vector<SegmentSnapshot>& segments) const
{
    std::string json;
    json.reserve(256 + (segments.size() * 128));
    json += "{\"type\":\"render.snapshot\",\"sequence\":";
    json += std::to_string(sequence);
    json += ",\"segments\":[";

    for (size_t segmentIndex = 0; segmentIndex < segments.size(); ++segmentIndex)
    {
        if (segmentIndex > 0)
        {
            json += ',';
        }

        const SegmentSnapshot& segment = segments[segmentIndex];
        json += "{\"segmentKey\":\"";
        appendJsonEscaped(json, segment.segmentKey);
        json += "\",\"nextEligibleFrameIndex\":";
        json += std::to_string(segment.nextEligibleFrameIndex);
        json += ",\"rgb16\":[";

        for (size_t valueIndex = 0; valueIndex < segment.rgb16.size(); ++valueIndex)
        {
            if (valueIndex > 0)
            {
                json += ',';
            }

            json += std::to_string(segment.rgb16[valueIndex]);
        }

        json += "]}";
    }

    json += "]}";
    return json;
}

} // namespace PicoLED
