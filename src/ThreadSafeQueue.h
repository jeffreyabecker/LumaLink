#pragma once

#include <cstddef>

namespace lumalink
{

template <typename TValue> class ThreadSafeQueue
{
  public:
    virtual ~ThreadSafeQueue() = default;

    ThreadSafeQueue() = default;
    ThreadSafeQueue(const ThreadSafeQueue&) = delete;
    ThreadSafeQueue& operator=(const ThreadSafeQueue&) = delete;
    ThreadSafeQueue(ThreadSafeQueue&&) = default;
    ThreadSafeQueue& operator=(ThreadSafeQueue&&) = default;

    virtual bool enqueue(TValue&& value) = 0;
    virtual bool tryDequeue(TValue& value) = 0;
    virtual std::size_t count() const = 0;
    virtual void clear() = 0;
    virtual void shutdown() = 0;
    virtual bool isShutdown() const = 0;
};

} // namespace lumalink