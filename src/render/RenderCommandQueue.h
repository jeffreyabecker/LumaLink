#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "render/RenderCommand.h"

namespace LumaLink
{

#ifndef LUMALINK_RENDER_COMMAND_QUEUE_DEPTH
#define LUMALINK_RENDER_COMMAND_QUEUE_DEPTH 32
#endif
static constexpr std::size_t RenderCommandQueueDepth = LUMALINK_RENDER_COMMAND_QUEUE_DEPTH;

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

} // namespace LumaLink