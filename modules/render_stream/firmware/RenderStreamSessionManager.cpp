#include "modules/render_stream/firmware/RenderStreamSessionManager.h"

#include <algorithm>
#include <string>

#include <LumaLinkJson.h>

#include "modules/render_stream/firmware/CapturedFrame.h"

#include <lumalink/http/websocket/WebSocketCallbacks.h>
#include <lumalink/http/websocket/WebSocketContext.h>

namespace lumalink::render_stream
{

lumalink::http::websocket::WebSocketCallbacks SessionManager::makeCallbacks()
{
    return lumalink::http::websocket::WebSocketCallbacks{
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
}

bool SessionManager::hasClients() const
{
    std::lock_guard<std::mutex> lock(sessionsMutex_);
    return !wsSessions_.empty();
}

void SessionManager::broadcastFrame(const CapturedFrame& frame)
{
    JsonDocument doc;
    lumalink::json::serialize<CapturedFrameSpec>(frame, doc);
    std::string payload;
    serializeJson(doc, payload);

    std::lock_guard<std::mutex> lock(sessionsMutex_);
    lastPayload_ = payload;

    for (auto* session : wsSessions_)
    {
        if (session->isOpen())
        {
            session->sendText(payload);
        }
    }
}

void SessionManager::addSession(lumalink::http::websocket::WebSocketContext& session)
{
    std::lock_guard<std::mutex> lock(sessionsMutex_);
    wsSessions_.push_back(&session);

    if (!lastPayload_.empty() && session.isOpen())
    {
        session.sendText(lastPayload_);
    }
}

void SessionManager::removeSession(lumalink::http::websocket::WebSocketContext& session)
{
    std::lock_guard<std::mutex> lock(sessionsMutex_);
    wsSessions_.erase(std::remove(wsSessions_.begin(), wsSessions_.end(), &session), wsSessions_.end());
}

} // namespace lumalink::render_stream
