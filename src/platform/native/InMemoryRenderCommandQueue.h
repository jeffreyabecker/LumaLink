#pragma once

#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include <cstddef>
#include <deque>

#include "render/RenderCommandQueue.h"

namespace LumaLink
{

class InMemoryRenderCommandQueue final : public IRenderCommandQueue
{
  public:
    explicit InMemoryRenderCommandQueue(std::size_t capacity = RenderCommandQueueDepth) : capacity_(capacity) {}

    InMemoryRenderCommandQueue(const InMemoryRenderCommandQueue&) = delete;
    InMemoryRenderCommandQueue& operator=(const InMemoryRenderCommandQueue&) = delete;
    InMemoryRenderCommandQueue(InMemoryRenderCommandQueue&&) = default;
    InMemoryRenderCommandQueue& operator=(InMemoryRenderCommandQueue&&) = default;

    [[nodiscard]] bool enqueue(RenderCommandBatch&& commandBatch) override
    {
        if (commandBatch.empty())
        {
            return false;
        }

        const std::size_t batchSize = commandBatch.size();
        if ((queuedCommandCount_ + batchSize) > capacity_)
        {
            return false;
        }

        queuedCommandCount_ += batchSize;
        commands_.push_back(std::move(commandBatch));
        return true;
    }

    [[nodiscard]] bool tryDequeue(RenderCommandBatch& commandBatch) override
    {
        if (commands_.empty())
        {
            return false;
        }

        commandBatch = std::move(commands_.front());
        queuedCommandCount_ -= commandBatch.size();
        commands_.pop_front();
        return true;
    }

    [[nodiscard]] std::size_t count() const override { return queuedCommandCount_; }

    void clear() override
    {
        commands_.clear();
        queuedCommandCount_ = 0;
    }

  private:
    std::size_t capacity_ = 0;
    std::size_t queuedCommandCount_ = 0;
    std::deque<RenderCommandBatch> commands_{};
};

} // namespace LumaLink

#endif // LUMALINK_PLATFORM_NATIVE
