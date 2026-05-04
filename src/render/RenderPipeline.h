#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "render/RenderCommand.h"
#include "render/RenderPipelineState.h"
#include "ThreadSafeQueue.h"

namespace lumalink
{

class RenderPipeline : private RenderPipelineState
{
  public:
    using PostRenderCallback = std::function<void(const RenderPipeline&)>;

    RenderPipeline(ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue,
                   const ICreateRenderingResources& renderingResources, ILoggerFactory& loggerFactory);

    bool loop();
    bool registerPostRenderCallback(std::string ownerKey, PostRenderCallback callback);
    uint32_t currentTickIndex() const{ return frameTimingContext.tickIndex; }
    const std::map<std::string, RenderSegmentState>& runtimeSegments() const;

  private:
    friend struct RenderPipelineTestAccess;

    struct PostRenderCallbackRegistration
    {
        std::string ownerKey{};
        PostRenderCallback callback{};
    };

    ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue_;
    std::vector<PostRenderCallbackRegistration> postRenderCallbacks_{};
    Logger commandLogger_;
    Logger frameLogger_;
    Logger outputLogger_;
    Logger loopLogger_;
    Logger callbackLogger_;

    bool idleStatePublished_ = false;

    bool applyCommand(const RenderCommand& command);
    bool drainCommandQueue();
    bool renderDueFrame(const render::EffectRenderingContext& frameTimingContext);
    bool showOutputs();
    void clearOutputPixels(lw::PixelView<lw::Color>& pixels) const;
    std::string formatSegmentPixels(std::string_view segmentKey, const RenderSegmentState& runtimeSegment) const;
    void notifyPostRenderCallbacks();
};

} // namespace lumalink
