#pragma once

#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_ARDUINO

#include <FreeRTOS.h>
#include <queue.h>

#include "render/RenderCommandQueue.h"

namespace lumalink
{

class FreeRTOSRenderCommandQueue final : public IRenderCommandQueue
{
  public:
    explicit FreeRTOSRenderCommandQueue(UBaseType_t capacity = static_cast<UBaseType_t>(RenderCommandQueueDepth))
        : queueHandle_(xQueueCreate(capacity, sizeof(RenderCommandBatch*)))
    {
    }

    FreeRTOSRenderCommandQueue(const FreeRTOSRenderCommandQueue&) = delete;
    FreeRTOSRenderCommandQueue& operator=(const FreeRTOSRenderCommandQueue&) = delete;
    FreeRTOSRenderCommandQueue(FreeRTOSRenderCommandQueue&&) = delete;
    FreeRTOSRenderCommandQueue& operator=(FreeRTOSRenderCommandQueue&&) = delete;

    ~FreeRTOSRenderCommandQueue() override
    {
        clear();

        if (queueHandle_ != nullptr)
        {
            vQueueDelete(queueHandle_);
            queueHandle_ = nullptr;
        }
    }

     bool enqueue(RenderCommandBatch&& commandBatch) override
    {
        if (shutdown_ || queueHandle_ == nullptr)
        {
            return false;
        }

        std::unique_ptr<RenderCommandBatch> ownedBatch = std::make_unique<RenderCommandBatch>(std::move(commandBatch));
        RenderCommandBatch* batchHandle = ownedBatch.get();

        if (xQueueSend(queueHandle_, &batchHandle, 0) != pdTRUE)
        {
            return false;
        }

        (void)ownedBatch.release();
        return true;
    }

     bool tryDequeue(RenderCommandBatch& commandBatch) override
    {
        if (queueHandle_ == nullptr)
        {
            return false;
        }

        RenderCommandBatch* batchHandle = nullptr;

        if (xQueueReceive(queueHandle_, &batchHandle, 0) != pdTRUE || batchHandle == nullptr)
        {
            return false;
        }

        std::unique_ptr<RenderCommandBatch> ownedBatch(batchHandle);
        commandBatch = std::move(*ownedBatch);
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

        RenderCommandBatch* batchHandle = nullptr;
        while (xQueueReceive(queueHandle_, &batchHandle, 0) == pdTRUE)
        {
            delete batchHandle;
            batchHandle = nullptr;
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
