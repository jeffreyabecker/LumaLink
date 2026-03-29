#pragma once

#include <memory>
#include <string>
#include <vector>

#include "kernel/Tasks.h"
#include "module/Module.h"

#include <websocket/WebSocketContext.h>

namespace HttpServerAdvanced
{
class WebServerConfig;
}

namespace PicoLED
{

class Logger;
class RenderPipeline;

class RenderStreamModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "render-stream";

    RenderStreamModule();
    ~RenderStreamModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    bool start(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

  private:
    struct SegmentSnapshot
    {
        std::string segmentKey;
        uint32_t nextEligibleFrameIndex = 0;
        std::vector<uint16_t> rgb16;
    };

    struct SnapshotState
    {
        uint64_t sequence = 0;
        std::vector<SegmentSnapshot> segments;
    };

    [[nodiscard]] bool registerRoutes();
    [[nodiscard]] bool registerTasks();
    [[nodiscard]] bool registerRenderCallback();
    void captureSnapshot(const RenderPipeline& pipeline);
    void broadcastLoop();

    [[nodiscard]] std::string snapshotToJson(uint64_t sequence, const std::vector<SegmentSnapshot>& segments) const;

    HttpServerConfig* httpConfig_ = nullptr;
    RenderPipeline* renderPipeline_ = nullptr;
    Tasks* tasks_ = nullptr;
    Logger* logger_ = nullptr;

    std::vector<HttpServerAdvanced::WebSocketContext*> sessions_;

    SnapshotState snapshot_{};
    uint64_t lastBroadcastSequence_ = 0;

    bool routesRegistered_ = false;
    bool callbackRegistered_ = false;
    bool taskRegistered_ = false;
};

} // namespace PicoLED
