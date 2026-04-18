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

class RenderPipeline
{
  public:
    using PostRenderCallback = std::function<void(const RenderPipeline&)>;

    RenderPipeline(ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue,
                   const ICreateRenderingResources& renderingResources, Logger& logger);

    bool loop();
    bool registerPostRenderCallback(std::string ownerKey, PostRenderCallback callback);

    const std::map<std::string, RenderSegmentState>& runtimeSegments() const;

  private:
    friend struct RenderPipelineTestAccess;

    struct PostRenderCallbackRegistration
    {
        std::string ownerKey{};
        PostRenderCallback callback{};
    };

    ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue_;
    RenderPipelineState state_{};
    std::vector<PostRenderCallbackRegistration> postRenderCallbacks_{};

    bool idleStatePublished_ = false;
    uint32_t pipelineTickIndex_ = 0;

    bool applyCommand(const RenderCommand& command);
    bool drainCommandQueue();
    bool renderDueFrame(const render::EffectRenderingContext& frameTimingContext);
    bool showOutputs();
    void clearOutputPixels(lw::PixelView<lw::Color>& pixels) const;
    std::string formatSegmentPixels(std::string_view segmentKey, const RenderSegmentState& runtimeSegment) const;
    void notifyPostRenderCallbacks() const;
};

} // namespace lumalink
