#pragma once

#include <cstddef>
#include <deque>
#include <memory>
#include <utility>
#include <vector>

#include "render/RenderCommand.h"

namespace PicoLED
{

#ifndef PICOLED_RENDER_COMMAND_QUEUE_DEPTH
#define PICOLED_RENDER_COMMAND_QUEUE_DEPTH 32
#endif
static constexpr std::size_t RenderCommandQueueDepth = PICOLED_RENDER_COMMAND_QUEUE_DEPTH;

class IRenderCommandQueue
{
  public:
    virtual ~IRenderCommandQueue() = default;

    IRenderCommandQueue() = default;
    IRenderCommandQueue(const IRenderCommandQueue&) = delete;
    IRenderCommandQueue& operator=(const IRenderCommandQueue&) = delete;
    IRenderCommandQueue(IRenderCommandQueue&&) = default;
    IRenderCommandQueue& operator=(IRenderCommandQueue&&) = default;

    [[nodiscard]] virtual bool enqueue(RenderCommandBatch&& commandBatch) = 0;
    [[nodiscard]] virtual bool tryDequeue(RenderCommandBatch& commandBatch) = 0;
    [[nodiscard]] virtual std::size_t count() const = 0;
    virtual void clear() = 0;
};

class InMemoryRenderCommandQueue final : public IRenderCommandQueue
{
  public:
    explicit InMemoryRenderCommandQueue(const std::size_t capacity = RenderCommandQueueDepth) : capacity_(capacity) {}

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

} // namespace PicoLED