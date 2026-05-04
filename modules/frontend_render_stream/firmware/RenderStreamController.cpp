#include "RenderStreamController.h"

#include <ArduinoJson/MsgPack/MsgPackBinary.hpp>
#include <ArduinoJson/MsgPack/MsgPackSerializer.hpp>

#include <span>
#include <vector>
#include "lumalink/http/websocket/WebSocketContext.h"

namespace lumalink::render_stream
{

namespace
{
std::vector<uint32_t> createPixelData(const lw::PixelView<lw::Color>& srcPixels)
{
    std::vector<uint32_t> pixels(srcPixels.size());
    if (srcPixels.size() > 0)
    {
        for (size_t i = 0; i < srcPixels.size(); ++i)
        {
            const lw::Color& color = srcPixels[i];
            const uint32_t red = static_cast<uint32_t>(color['R'] >> 8U);
            const uint32_t green = static_cast<uint32_t>(color['G'] >> 8U);
            const uint32_t blue = static_cast<uint32_t>(color['B'] >> 8U);
            (pixels)[i] = (red << 16U) | (green << 8U) | blue;
        }
    }
    return pixels;
}

std::vector<uint8_t> packPixelBytes(const std::vector<uint32_t>& pixels)
{
    std::vector<uint8_t> packed;
    packed.reserve(pixels.size() * 3U);
    for (const uint32_t pixel : pixels)
    {
        packed.push_back(static_cast<uint8_t>((pixel >> 16U) & 0xFFU));
        packed.push_back(static_cast<uint8_t>((pixel >> 8U) & 0xFFU));
        packed.push_back(static_cast<uint8_t>(pixel & 0xFFU));
    }

    return packed;
}

} // namespace

RenderStreamController::~RenderStreamController() = default;

void RenderStreamController::addWebSocketContext(lumalink::http::websocket::WebSocketContext* context)
{
    std::lock_guard<std::mutex> lock(activeWebSocketContextsMutex_);
    activeWebSocketContexts_.push_back(context);
}
void RenderStreamController::removeWebSocketContext(lumalink::http::websocket::WebSocketContext* context)
{
    std::lock_guard<std::mutex> lock(activeWebSocketContextsMutex_);
    activeWebSocketContexts_.erase(
        std::remove(activeWebSocketContexts_.begin(), activeWebSocketContexts_.end(), context),
        activeWebSocketContexts_.end());
}
void RenderStreamController::broadcastLoop()
{
    std::vector<SnapshotState> snapshotsToBroadcast;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (pendingSnapshots_.empty() || pendingSnapshots_.size() < lumalink::render_stream::RenderStreamBufferSize)
        {
            return;
        }

        snapshotsToBroadcast.swap(pendingSnapshots_);
    }

    JsonDocument document;
    JsonObject root = document.to<JsonObject>();
    root["type"] = "render.snapshot.batch";
    root["sequence"] = snapshotsToBroadcast.back().sequence;

    JsonArray snapshotsArray = root.createNestedArray("snapshots");

    size_t totalSegments = 0;
    for (const SnapshotState& snapshot : snapshotsToBroadcast)
    {
        totalSegments += snapshot.segments.size();
    }

    std::vector<std::vector<uint8_t>> segmentPixelBuffers;
    segmentPixelBuffers.reserve(totalSegments);

    for (const SnapshotState& snapshot : snapshotsToBroadcast)
    {
        JsonObject snapshotObject = snapshotsArray.createNestedObject();
        snapshotObject["sequence"] = snapshot.sequence;

        JsonObject segmentsObject = snapshotObject.createNestedObject("segments");
        for (const SegmentSnapshot& segment : snapshot.segments)
        {
            JsonObject segmentObject = segmentsObject.createNestedObject(segment.segmentKey);
            segmentObject["enabled"] = true;
            segmentObject["sequence"] = snapshot.sequence;

            segmentPixelBuffers.push_back(packPixelBytes(segment.pixels));
            const auto& pixelBytes = segmentPixelBuffers.back();
            segmentObject["pixels"].set(MsgPackBinary(pixelBytes.data(), pixelBytes.size()));
        }
    }

    const size_t bytesNeeded = measureMsgPack(document.as<JsonVariantConst>());
    binaryMessageBuffer_.assign(bytesNeeded, 0U);
    const size_t bytesWritten =
        serializeMsgPack(document.as<JsonVariantConst>(), binaryMessageBuffer_.data(), binaryMessageBuffer_.size());
    binaryMessageBuffer_.resize(bytesWritten);

    // Broadcast to all active WebSocket contexts
    std::lock_guard<std::mutex> lock(activeWebSocketContextsMutex_);
    for (lumalink::http::websocket::WebSocketContext* context : activeWebSocketContexts_)
    {
        context->sendBinary(binaryMessageBuffer_);
    }
}
void RenderStreamController::sendSnapshot(lumalink::http::websocket::WebSocketContext& context)
{
    std::lock_guard<std::mutex> lock(stateMutex_);
    if (binaryMessageBuffer_.empty())
    {
        return;
    }
    context.sendBinary(binaryMessageBuffer_);
}
lumalink::http::handlers::IHttpHandler::HandlerResult
RenderStreamController::handleWebSocketUpgrade(lumalink::http::core::HttpRequestContext& context)
{
    lumalink::http::websocket::WebSocketCallbacks callbacks;

    callbacks.onOpen = [this](lumalink::http::websocket::WebSocketContext& websocketContext)
    {
        addWebSocketContext(&websocketContext);
        sendSnapshot(websocketContext);
    };

    callbacks.onText = [](lumalink::http::websocket::WebSocketContext& websocketContext, std::string_view message) {};

    callbacks.onBinary =
        [this](lumalink::http::websocket::WebSocketContext& websocketContext, std::span<const std::uint8_t> payload)
    {
        
    };

    callbacks.onClose = [this](lumalink::http::websocket::WebSocketContext& websocketContext, std::uint16_t closeCode,
                               std::string_view reason) { removeWebSocketContext(&websocketContext); };

    callbacks.onError = [this](lumalink::http::websocket::WebSocketContext& websocketContext, std::string_view error)
    { removeWebSocketContext(&websocketContext); };

    return upgradeHandler_.handle(context, callbacks);
}
void RenderStreamController::captureSnapshot(const RenderPipeline& pipeline)
{

    SnapshotState nextSnapshot;
    for (auto& [segmentKey, runtimeSegment] : pipeline.runtimeSegments())
    {
        SegmentSnapshot segmentSnapshot;
        segmentSnapshot.segmentKey = segmentKey;
        segmentSnapshot.pixels = createPixelData(runtimeSegment.pixels);
        nextSnapshot.segments.push_back(std::move(segmentSnapshot));
    }
    std::lock_guard<std::mutex> lock(stateMutex_);
    nextSnapshot.sequence =
        pipeline
            .currentTickIndex(); // use the pipeline's tick index as the snapshot sequence number to ensure monotonicity and to allow consumers to correlate snapshots with the pipeline's internal timing
    pendingSnapshots_.push_back(std::move(nextSnapshot));
}
} // namespace lumalink::render_stream
