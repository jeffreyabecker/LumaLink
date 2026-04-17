#pragma once

#include <memory>
#include <cstdint>
#include <string>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "Tasks.h"
#include "module/Module.h"
#include <LumaLinkHttp.h>

namespace lumalink
{

class Logger;
class RenderPipeline;

class RenderStreamModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "render-stream";

    explicit RenderStreamModule(Logger& logger);
    ~RenderStreamModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    bool start(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

  private:
    struct SegmentSnapshot
    {
        SegmentSnapshot(std::string key, const uint32_t nextEligibleFrameIndexValue)
            : segmentKey(std::move(key)), nextEligibleFrameIndex(nextEligibleFrameIndexValue), pixels()
        {
        }

        std::string segmentKey;
        std::vector<std::string> outputKeys;
        bool enabled = true;
        std::string renderMode;
        uint32_t nextEligibleFrameIndex = 0;
        std::vector<uint64_t> pixels;
    };

    struct SnapshotState
    {
        uint64_t sequence = 0;
        std::vector<SegmentSnapshot> segments;
    };

    void captureDependencies(ServiceRegistry& services);
     bool registerRoutes();
     bool registerTasks();
     bool registerRenderCallback();
    void captureSnapshot(const RenderPipeline& pipeline);
    void broadcastLoop();

     std::vector<uint8_t> snapshotToMsgPack(uint64_t sequence,
                                                         const std::vector<SegmentSnapshot>& segments) const;

    lumalink::http::server::WebServerConfig* httpConfig_ = nullptr;
    RenderPipeline* renderPipeline_ = nullptr;
    Tasks* tasks_ = nullptr;
    Logger& logger_;

    std::vector<lumalink::http::websocket::WebSocketContext*> sessions_;

    SnapshotState snapshot_{};
    uint64_t lastBroadcastSequence_ = 0;

    bool routesRegistered_ = false;
    bool callbackRegistered_ = false;
    bool taskRegistered_ = false;
};

} // namespace lumalink
