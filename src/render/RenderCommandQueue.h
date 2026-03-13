#pragma once

#include <cstddef>
#include <deque>
#include <utility>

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

    [[nodiscard]] virtual bool enqueue(RenderCommand command) = 0;
    [[nodiscard]] virtual bool tryDequeue(RenderCommand& command) = 0;
    [[nodiscard]] virtual std::size_t count() const = 0;
    virtual void clear() = 0;
};

class InMemoryRenderCommandQueue final : public IRenderCommandQueue
{
  public:
    explicit InMemoryRenderCommandQueue(const std::size_t capacity = RenderCommandQueueDepth) : capacity_(capacity) {}

    [[nodiscard]] bool enqueue(RenderCommand command) override
    {
        if (commands_.size() >= capacity_)
        {
            return false;
        }

        commands_.push_back(std::move(command));
        return true;
    }

    [[nodiscard]] bool tryDequeue(RenderCommand& command) override
    {
        if (commands_.empty())
        {
            return false;
        }

        command = std::move(commands_.front());
        commands_.pop_front();
        return true;
    }

    [[nodiscard]] std::size_t count() const override { return commands_.size(); }

    void clear() override { commands_.clear(); }

  private:
    std::size_t capacity_ = 0;
    std::deque<RenderCommand> commands_{};
};

} // namespace PicoLED