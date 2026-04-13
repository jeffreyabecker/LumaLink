#pragma once

#include <cstddef>

namespace lumalink
{

#ifndef LUMALINK_RENDER_COMMAND_QUEUE_DEPTH
#define LUMALINK_RENDER_COMMAND_QUEUE_DEPTH 32
#endif
static constexpr std::size_t RenderCommandQueueDepth = LUMALINK_RENDER_COMMAND_QUEUE_DEPTH;

} // namespace lumalink