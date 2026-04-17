#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "render/RenderCommandQueueDrainer.h"
#include "render/RenderCommand.h"
#include "render/RenderCommandQueue.h"
#include "render/RenderFrameRenderer.h"
#include "render/RenderPipelineDependencies.h"
#include "render/RenderPipelineState.h"
#include "render/RenderStateTypes.h"
#include "ThreadSafeQueue.h"

namespace lumalink
{

class RenderPipeline
{
  public:
    using PostRenderCallback = std::function<void(const RenderPipeline&)>;

    RenderPipeline(ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue, ICreateOutputBusses& outputFactory,
                   const IFindEffectRegistrations& effectManager, const ICreatePalettes& paletteCatalogStore,
                   Logger& logger);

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
    RenderPipelineDependencies dependencies_;
    RenderPipelineState state_{};
    std::vector<PostRenderCallbackRegistration> postRenderCallbacks_{};

    bool idleStatePublished_ = false;
    uint32_t pipelineTickIndex_ = 0;
    RenderCommandQueueDrainer commandQueueDrainer_;
    RenderFrameRenderer frameRenderer_;

    bool applyCommand(const RenderCommand& command);
    bool showOutputs();
    void clearOutputPixels(lw::PixelView<lw::Color>& pixels) const;
    void notifyPostRenderCallbacks() const;
};

} // namespace lumalink
