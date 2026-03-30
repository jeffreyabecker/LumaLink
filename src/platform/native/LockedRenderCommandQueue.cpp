#include "platform/native/LockedRenderCommandQueue.h"

#if PICOLED_PLATFORM_NATIVE

#include <mutex>

namespace PicoLED
{

LockedRenderCommandQueue::LockedRenderCommandQueue(std::size_t capacity)
    : queue_(capacity)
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

} // namespace PicoLED

#endif // PICOLED_PLATFORM_NATIVE
