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

    [[nodiscard]] virtual bool enqueue(RenderCommandBatch commands) = 0;
    [[nodiscard]] virtual bool tryDequeue(RenderCommandBatch& commands) = 0;
    [[nodiscard]] virtual std::size_t count() const = 0;
    virtual void clear() = 0;
};

class InMemoryRenderCommandQueue final : public IRenderCommandQueue
{
  public:
    explicit InMemoryRenderCommandQueue(const std::size_t capacity = RenderCommandQueueDepth) : capacity_(capacity) {}

    [[nodiscard]] bool enqueue(RenderCommandBatch commands) override
    {
        if (commands.empty())
        {
            return false;
        }

        for (const RenderCommandPtr& command : commands)
        {
            if (command == nullptr)
            {
                return false;
            }
        }

        if ((queuedCommandCount_ + commands.size()) > capacity_)
        {
            return false;
        }

        queuedCommandCount_ += commands.size();
        commands_.push_back(std::move(commands));
        return true;
    }

    [[nodiscard]] bool tryDequeue(RenderCommandBatch& commands) override
    {
        if (commands_.empty())
        {
            return false;
        }

        commands = std::move(commands_.front());
        queuedCommandCount_ -= commands.size();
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