// RenderStreamModule — captures rendered frame data via the post-render callback
// and exposes it for push to WebSocket clients on a separate task.
//
// Platform support: native_app and native_tests only. Not supported on embedded
// systems. Depends on std::mutex (not available on bare-metal/FreeRTOS targets),
// dynamic allocation for frame snapshots, and the lumalink::http::websocket
// infrastructure.

#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "module/Module.h"
#include "modules/render_stream/firmware/CapturedFrame.h"

namespace lumalink
{

class RenderPipeline;
class TaskContext;
class Tasks;
} // namespace lumalink

namespace lumalink::http::websocket
{

class WebSocketContext;
struct WebSocketCallbacks;
} // namespace lumalink::http::websocket

namespace lumalink::render_stream
{

class RenderStreamModule : public lumalink::Module
{
    friend struct RenderStreamTestAccess;
  public:
    static constexpr std::string_view ModuleName = "render.stream";
    static constexpr std::string_view PushTaskName = "render-stream.push";
    static constexpr std::string_view PushTaskOwner = "render_stream";

    RenderStreamModule();
    ~RenderStreamModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    bool start(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

    std::unique_ptr<CapturedFrame> takeCapturedFrame();

  private:
    void captureFrame(const RenderPipeline& pipeline);
    void pushLoop(TaskContext& taskContext);
    void addSession(lumalink::http::websocket::WebSocketContext& session);
    void removeSession(lumalink::http::websocket::WebSocketContext& session);

    RenderPipeline* pipeline_ = nullptr;
    Tasks* tasks_ = nullptr;

    std::mutex frameMutex_{};
    std::unique_ptr<CapturedFrame> capturedFrame_{};

    std::mutex sessionsMutex_{};
    std::vector<lumalink::http::websocket::WebSocketContext*> wsSessions_{};

    bool shutdownRequested_ = false;
};

} // namespace lumalink::render_stream
