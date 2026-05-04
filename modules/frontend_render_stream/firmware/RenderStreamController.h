#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <LumaWave.h>
#include <LumaLinkHttp.h>
#include <LumaLinkJson.h>
#include "render/RenderPipeline.h"
#include "RenderStreamState.h"
#include <memory>
#include <vector>
#include <string>
namespace lumalink::render_stream
{

constexpr uint8_t RenderStreamBufferSize = 15;
class RenderStreamController
{
  public:
    RenderStreamController() = default;
    ~RenderStreamController();

    lumalink::http::handlers::IHttpHandler::HandlerResult
    handleWebSocketUpgrade(lumalink::http::core::HttpRequestContext& context);
    void captureSnapshot(const RenderPipeline& pipeline);
    void broadcastLoop();

  private:

    uint64_t lastBroadcastSequence_ = 0;
    lumalink::http::websocket::WebSocketUpgradeHandler upgradeHandler_;

    void addWebSocketContext(lumalink::http::websocket::WebSocketContext* context);
    void removeWebSocketContext(lumalink::http::websocket::WebSocketContext* context);
    void sendSnapshot(lumalink::http::websocket::WebSocketContext& context);



    std::vector<lumalink::http::websocket::WebSocketContext*> activeWebSocketContexts_;
    std::vector<SnapshotState> pendingSnapshots_;
    std::mutex activeWebSocketContextsMutex_;
    std::mutex stateMutex_;
    std::vector<uint8_t> binaryMessageBuffer_;
};

} // namespace lumalink::render_stream