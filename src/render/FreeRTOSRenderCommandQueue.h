#pragma once

#include <cstddef>
#include <memory>
#include <utility>

#include "render/RenderCommandQueue.h"
#include "util/FreeRTOS.h"

namespace PicoLED
{

class FreeRTOSRenderCommandQueue final : public IRenderCommandQueue
{
  public:
    explicit FreeRTOSRenderCommandQueue(const UBaseType_t capacity = RenderCommandQueueDepth)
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

    [[nodiscard]] bool enqueue(RenderCommandBatch&& commandBatch) override
    {
        if (commandBatch.empty() || queueHandle_ == nullptr)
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

    [[nodiscard]] bool tryDequeue(RenderCommandBatch& commandBatch) override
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

    [[nodiscard]] std::size_t count() const override
    {
        if (queueHandle_ == nullptr)
        {
            return 0;
        }

        return uxQueueMessagesWaiting(queueHandle_);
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

  private:
    QueueHandle_t queueHandle_ = nullptr;
};

} // namespace PicoLED