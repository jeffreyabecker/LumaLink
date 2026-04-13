#pragma once

#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_ARDUINO

#include <cstddef>
#include <memory>

#include <FreeRTOS.h>
#include <queue.h>

#include "kernel/ThreadSafeQueue.h"

namespace lumalink
{

template<typename TValue>
class FreeRTOSThreadSafeQueue final : public ThreadSafeQueue<TValue>
{
  public:
    explicit FreeRTOSThreadSafeQueue(UBaseType_t capacity)
        : queueHandle_(xQueueCreate(capacity, sizeof(TValue*)))
    {
    }

    FreeRTOSThreadSafeQueue(const FreeRTOSThreadSafeQueue&) = delete;
    FreeRTOSThreadSafeQueue& operator=(const FreeRTOSThreadSafeQueue&) = delete;
    FreeRTOSThreadSafeQueue(FreeRTOSThreadSafeQueue&&) = delete;
    FreeRTOSThreadSafeQueue& operator=(FreeRTOSThreadSafeQueue&&) = delete;

    ~FreeRTOSThreadSafeQueue() override
    {
        clear();

        if (queueHandle_ != nullptr)
        {
            vQueueDelete(queueHandle_);
            queueHandle_ = nullptr;
        }
    }

    bool enqueue(TValue&& value) override
    {
        if (shutdown_ || queueHandle_ == nullptr)
        {
            return false;
        }

        std::unique_ptr<TValue> owned = std::make_unique<TValue>(std::move(value));
        TValue* handle = owned.get();

        if (xQueueSend(queueHandle_, &handle, 0) != pdTRUE)
        {
            return false;
        }

        (void)owned.release();
        return true;
    }

    bool tryDequeue(TValue& value) override
    {
        if (queueHandle_ == nullptr)
        {
            return false;
        }

        TValue* handle = nullptr;

        if (xQueueReceive(queueHandle_, &handle, 0) != pdTRUE || handle == nullptr)
        {
            return false;
        }

        std::unique_ptr<TValue> owned(handle);
        value = std::move(*owned);
        return true;
    }

    std::size_t count() const override
    {
        if (queueHandle_ == nullptr)
        {
            return 0;
        }

        return static_cast<std::size_t>(uxQueueMessagesWaiting(queueHandle_));
    }

    void clear() override
    {
        if (queueHandle_ == nullptr)
        {
            return;
        }

        TValue* handle = nullptr;
        while (xQueueReceive(queueHandle_, &handle, 0) == pdTRUE)
        {
            delete handle;
            handle = nullptr;
        }

        xQueueReset(queueHandle_);
    }

    void shutdown() override
    {
        shutdown_ = true;
    }

    bool isShutdown() const override
    {
        return shutdown_;
    }

  private:
    QueueHandle_t queueHandle_ = nullptr;
    bool shutdown_ = false;
};

} // namespace lumalink

#endif // LUMALINK_PLATFORM_ARDUINO
