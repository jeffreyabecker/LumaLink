#pragma once

#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include <cstddef>
#include <deque>
#include <mutex>
#include <utility>

#include "platform/ThreadSafeQueue.h"

namespace lumalink
{

template<typename TValue>
class NativeThreadSafeQueue final : public ThreadSafeQueue<TValue>
{
  public:
        NativeThreadSafeQueue() : NativeThreadSafeQueue(16)
        {
        }

    explicit NativeThreadSafeQueue(const std::size_t capacity) : capacity_(capacity)
    {
    }

    NativeThreadSafeQueue(const NativeThreadSafeQueue&) = delete;
    NativeThreadSafeQueue& operator=(const NativeThreadSafeQueue&) = delete;
    NativeThreadSafeQueue(NativeThreadSafeQueue&&) = delete;
    NativeThreadSafeQueue& operator=(NativeThreadSafeQueue&&) = delete;

    bool enqueue(TValue&& value) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (shutdown_ || entries_.size() >= capacity_)
        {
            return false;
        }

        entries_.push_back(std::move(value));
        return true;
    }

    bool tryDequeue(TValue& value) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (entries_.empty())
        {
            return false;
        }

        value = std::move(entries_.front());
        entries_.pop_front();
        return true;
    }

    std::size_t count() const override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return entries_.size();
    }

    void clear() override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        entries_.clear();
    }

    void shutdown() override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        shutdown_ = true;
    }

    bool isShutdown() const override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return shutdown_;
    }

  private:
    mutable std::mutex mutex_{};
    std::size_t capacity_ = 0;
    bool shutdown_ = false;
    std::deque<TValue> entries_{};
};

} // namespace lumalink

#endif // LUMALINK_PLATFORM_NATIVE