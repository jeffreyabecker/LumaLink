#include "platform/native/LockedRenderCommandQueue.h"

#if LUMALINK_PLATFORM_NATIVE

#include <mutex>

namespace lumalink
{

LockedRenderCommandQueue::LockedRenderCommandQueue(std::size_t capacity) : queue_(capacity)
{
}

bool LockedRenderCommandQueue::enqueue(RenderCommandBatch&& commandBatch)
{
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.enqueue(std::move(commandBatch));
}

bool LockedRenderCommandQueue::tryDequeue(RenderCommandBatch& commandBatch)
{
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.tryDequeue(commandBatch);
}

std::size_t LockedRenderCommandQueue::count() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.count();
}

void LockedRenderCommandQueue::clear()
{
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.clear();
}

} // namespace lumalink

#endif // LUMALINK_PLATFORM_NATIVE
