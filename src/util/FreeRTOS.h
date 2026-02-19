#pragma once

#include <Arduino.h>

#include <FreeRTOS.h>
#include <queue.h>
#include <semphr.h>

namespace PicoLED
{

    class Mutex
    {
    public:
        Mutex()
            : handle_(xSemaphoreCreateMutex()) // Use static allocation to avoid dynamic memory usage in the core
        {
        }

        ~Mutex()
        {
            if (handle_ != nullptr)
            {
                vSemaphoreDelete(handle_);
            }
        }

        Mutex(const Mutex &) = delete;
        Mutex &operator=(const Mutex &) = delete;

        Mutex(Mutex &&other) noexcept
            : handle_(other.handle_)
        {
            other.handle_ = nullptr;
        }

        Mutex &operator=(Mutex &&other) noexcept
        {
            if (this == &other)
            {
                return *this;
            }

            if (handle_ != nullptr)
            {
                vSemaphoreDelete(handle_);
            }

            handle_ = other.handle_;
            other.handle_ = nullptr;
            return *this;
        }

        [[nodiscard]] bool lock(TickType_t timeout = portMAX_DELAY)
        {
            if (handle_ == nullptr)
            {
                return false;
            }

            return xSemaphoreTake(handle_, timeout) == pdTRUE;
        }

        void unlock()
        {
            if (handle_ != nullptr)
            {
                xSemaphoreGive(handle_);
            }
        }

        [[nodiscard]] SemaphoreHandle_t nativeHandle() const
        {
            return handle_;
        }

        [[nodiscard]] bool valid() const
        {
            return handle_ != nullptr;
        }

    private:
        SemaphoreHandle_t handle_;
        StaticSemaphore_t storage_;
    };

    class MutexGuard
    {
    public:
        explicit MutexGuard(Mutex &mutex, TickType_t timeout = portMAX_DELAY)
            : mutex_(&mutex),
              locked_(mutex_->lock(timeout))
        {
        }

        explicit MutexGuard(SemaphoreHandle_t mutexHandle, TickType_t timeout = portMAX_DELAY)
            : mutexHandle_(mutexHandle),
              locked_(mutexHandle_ != nullptr && xSemaphoreTake(mutexHandle_, timeout) == pdTRUE)
        {
        }

        ~MutexGuard()
        {
            if (!locked_)
            {
                return;
            }

            if (mutexHandle_ != nullptr)
            {
                xSemaphoreGive(mutexHandle_);
                return;
            }

            if (mutex_ != nullptr)
            {
                mutex_->unlock();
            }
        }

        MutexGuard(const MutexGuard &) = delete;
        MutexGuard &operator=(const MutexGuard &) = delete;

        [[nodiscard]] bool locked() const
        {
            return locked_;
        }

    private:
        Mutex *mutex_ = nullptr;
        SemaphoreHandle_t mutexHandle_ = nullptr;
        bool locked_ = false;
    };

    template <typename T>
    class Queue
    {
    public:
        explicit Queue(UBaseType_t length)
            : handle_(xQueueCreate(length, sizeof(T)))
        {
        }

        ~Queue()
        {
            if (handle_ != nullptr)
            {
                vQueueDelete(handle_);
            }
        }

        Queue(const Queue &) = delete;
        Queue &operator=(const Queue &) = delete;

        Queue(Queue &&other) noexcept
            : handle_(other.handle_)
        {
            other.handle_ = nullptr;
        }

        Queue &operator=(Queue &&other) noexcept
        {
            if (this == &other)
            {
                return *this;
            }

            if (handle_ != nullptr)
            {
                vQueueDelete(handle_);
            }

            handle_ = other.handle_;
            other.handle_ = nullptr;
            return *this;
        }

        [[nodiscard]] bool send(const T &item, TickType_t timeout = 0)
        {
            if (handle_ == nullptr)
            {
                return false;
            }

            return xQueueSend(handle_, &item, timeout) == pdTRUE;
        }

        [[nodiscard]] bool sendFromIsr(const T &item, BaseType_t *higherPriorityTaskWoken)
        {
            if (handle_ == nullptr)
            {
                return false;
            }

            return xQueueSendFromISR(handle_, &item, higherPriorityTaskWoken) == pdTRUE;
        }

        [[nodiscard]] bool receive(T &outItem, TickType_t timeout = portMAX_DELAY)
        {
            if (handle_ == nullptr)
            {
                return false;
            }

            return xQueueReceive(handle_, &outItem, timeout) == pdTRUE;
        }

        [[nodiscard]] bool peek(T &outItem, TickType_t timeout = 0) const
        {
            if (handle_ == nullptr)
            {
                return false;
            }

            return xQueuePeek(handle_, &outItem, timeout) == pdTRUE;
        }

        [[nodiscard]] UBaseType_t count() const
        {
            if (handle_ == nullptr)
            {
                return 0;
            }

            return uxQueueMessagesWaiting(handle_);
        }

        void reset()
        {
            if (handle_ != nullptr)
            {
                xQueueReset(handle_);
            }
        }

        [[nodiscard]] QueueHandle_t nativeHandle() const
        {
            return handle_;
        }

        [[nodiscard]] bool valid() const
        {
            return handle_ != nullptr;
        }

    private:
        QueueHandle_t handle_;
    };

} // namespace PicoLED
