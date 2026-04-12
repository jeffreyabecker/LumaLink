#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "platform/ThreadSafeQueue.h"
#include "render/RenderCommand.h"

namespace lumalink
{

#ifndef LUMALINK_RENDER_COMMAND_QUEUE_DEPTH
#define LUMALINK_RENDER_COMMAND_QUEUE_DEPTH 32
#endif
static constexpr std::size_t RenderCommandQueueDepth = LUMALINK_RENDER_COMMAND_QUEUE_DEPTH;

using RenderCommandQueue = ThreadSafeQueue<RenderCommandBatch>;
using IRenderCommandQueue = RenderCommandQueue;

} // namespace lumalink