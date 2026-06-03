#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace lumalink::http::websocket
{

class WebSocketContext;
struct WebSocketCallbacks;
} // namespace lumalink::http::websocket

namespace lumalink::render_stream
{

struct CapturedFrame;

class SessionManager
{
  public:
    SessionManager() = default;
    ~SessionManager() = default;

    SessionManager(const SessionManager&) = delete;
    SessionManager& operator=(const SessionManager&) = delete;

    lumalink::http::websocket::WebSocketCallbacks makeCallbacks();

    bool hasClients() const;

    void broadcastFrame(const CapturedFrame& frame);

  private:
    void addSession(lumalink::http::websocket::WebSocketContext& session);
    void removeSession(lumalink::http::websocket::WebSocketContext& session);

    mutable std::mutex sessionsMutex_{};
    std::vector<lumalink::http::websocket::WebSocketContext*> wsSessions_{};
    std::string lastPayload_{};
};

} // namespace lumalink::render_stream
