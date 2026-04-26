#pragma once

#include <cstdint>
#include <string_view>

#include "Logger.h"
#include "Tasks.h"
#include "modules/frontend_render_stream/firmware/RenderStreamState.h"
#include "module/Module.h"
#include <LumaLinkHttp.h>

namespace lumalink
{

class RenderPipeline;

class RenderStreamModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "render-stream";

    explicit RenderStreamModule(Logger logger);
    ~RenderStreamModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    bool start(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

  private:
    void captureDependencies(ServiceRegistry& services);
    bool registerRoutes();
    bool registerTasks();
    bool registerRenderCallback();
    void captureSnapshot(const RenderPipeline& pipeline);
    void broadcastLoop();

    std::vector<uint8_t> snapshotToMsgPack(const render_stream::SnapshotState& snapshot) const;

    lumalink::http::server::WebServerConfig* httpConfig_ = nullptr;
    RenderPipeline* renderPipeline_ = nullptr;
    Tasks* tasks_ = nullptr;
    Logger logger_;

    std::vector<lumalink::http::websocket::WebSocketContext*> sessions_;
    std::vector<lumalink::http::websocket::WebSocketContext*> pendingInitialSnapshotSessions_;

    render_stream::SnapshotState snapshot_{};
    uint64_t lastBroadcastSequence_ = 0;
    uint64_t lastRemovedSegmentSequence_ = 0;

    bool routesRegistered_ = false;
    bool callbackRegistered_ = false;
    bool taskRegistered_ = false;
};

} // namespace lumalink
