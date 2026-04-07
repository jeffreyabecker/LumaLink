#pragma once

#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include <mutex>

#include "platform/native/InMemoryRenderCommandQueue.h"

namespace LumaLink
{

// Thread-safe render-command queue for native host builds.
// Wraps InMemoryRenderCommandQueue with a std::mutex so the control thread
// (enqueue via RenderingManager) and the render thread (tryDequeue via RenderPipeline)
// can access the queue without data races.
class LockedRenderCommandQueue final : public IRenderCommandQueue
{
  public:
    explicit LockedRenderCommandQueue(std::size_t capacity = RenderCommandQueueDepth);

    LockedRenderCommandQueue(const LockedRenderCommandQueue&) = delete;
    LockedRenderCommandQueue& operator=(const LockedRenderCommandQueue&) = delete;
    LockedRenderCommandQueue(LockedRenderCommandQueue&&) = delete;
    LockedRenderCommandQueue& operator=(LockedRenderCommandQueue&&) = delete;

    [[nodiscard]] bool enqueue(RenderCommandBatch&& commandBatch) override;
    [[nodiscard]] bool tryDequeue(RenderCommandBatch& commandBatch) override;
    [[nodiscard]] std::size_t count() const override;
    void clear() override;

  private:
    mutable std::mutex mutex_;
    InMemoryRenderCommandQueue queue_;
};

} // namespace LumaLink

#endif // LUMALINK_PLATFORM_NATIVE
