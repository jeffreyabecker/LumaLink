#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <atomic>
#include <thread>
#include <vector>

#include "platform/native/InMemoryRenderCommandQueue.h"
#include "platform/native/LockedRenderCommandQueue.h"

using LumaLink::InMemoryRenderCommandQueue;
using LumaLink::IRenderCommandQueue;
using LumaLink::LockedRenderCommandQueue;
using LumaLink::RenderCommandBatch;
using LumaLink::RenderCommandPtr;
using LumaLink::RenderCommandQueueDepth;

namespace
{

RenderCommandBatch makeBatch(std::size_t commandCount)
{
    RenderCommandBatch batch;
    for (std::size_t i = 0; i < commandCount; ++i)
    {
        batch.push_back(nullptr);
    }
    return batch;
}

// ── InMemoryRenderCommandQueue ──────────────────────────────────────────────

void test_in_memory_empty_on_construction()
{
    InMemoryRenderCommandQueue q;
    TEST_ASSERT_EQUAL_UINT32(0, q.count());
}

void test_in_memory_enqueue_and_dequeue_single_batch()
{
    InMemoryRenderCommandQueue q;
    RenderCommandBatch batch = makeBatch(3);
    TEST_ASSERT_TRUE(q.enqueue(std::move(batch)));
    TEST_ASSERT_EQUAL_UINT32(3, q.count());

    RenderCommandBatch dequeued;
    TEST_ASSERT_TRUE(q.tryDequeue(dequeued));
    TEST_ASSERT_EQUAL_UINT32(3, dequeued.size());
    TEST_ASSERT_EQUAL_UINT32(0, q.count());
}

void test_in_memory_dequeue_empty_returns_false()
{
    InMemoryRenderCommandQueue q;
    RenderCommandBatch out;
    TEST_ASSERT_FALSE(q.tryDequeue(out));
}

void test_in_memory_rejects_empty_batch()
{
    InMemoryRenderCommandQueue q;
    RenderCommandBatch empty;
    TEST_ASSERT_FALSE(q.enqueue(std::move(empty)));
    TEST_ASSERT_EQUAL_UINT32(0, q.count());
}

void test_in_memory_respects_capacity()
{
    InMemoryRenderCommandQueue q(4);
    TEST_ASSERT_TRUE(q.enqueue(makeBatch(2)));
    TEST_ASSERT_TRUE(q.enqueue(makeBatch(2)));
    TEST_ASSERT_FALSE(q.enqueue(makeBatch(1)));
}

void test_in_memory_fifo_ordering()
{
    InMemoryRenderCommandQueue q(32);

    RenderCommandBatch first = makeBatch(1);
    RenderCommandBatch second = makeBatch(2);
    RenderCommandBatch third = makeBatch(3);

    TEST_ASSERT_TRUE(q.enqueue(std::move(first)));
    TEST_ASSERT_TRUE(q.enqueue(std::move(second)));
    TEST_ASSERT_TRUE(q.enqueue(std::move(third)));

    RenderCommandBatch out;
    TEST_ASSERT_TRUE(q.tryDequeue(out));
    TEST_ASSERT_EQUAL_UINT32(1, out.size());
    TEST_ASSERT_TRUE(q.tryDequeue(out));
    TEST_ASSERT_EQUAL_UINT32(2, out.size());
    TEST_ASSERT_TRUE(q.tryDequeue(out));
    TEST_ASSERT_EQUAL_UINT32(3, out.size());
    TEST_ASSERT_FALSE(q.tryDequeue(out));
}

void test_in_memory_clear_resets_count()
{
    InMemoryRenderCommandQueue q;
    (void)q.enqueue(makeBatch(2));
    (void)q.enqueue(makeBatch(2));
    q.clear();
    TEST_ASSERT_EQUAL_UINT32(0, q.count());

    RenderCommandBatch out;
    TEST_ASSERT_FALSE(q.tryDequeue(out));
}

// ── LockedRenderCommandQueue ────────────────────────────────────────────────

void test_locked_empty_on_construction()
{
    LockedRenderCommandQueue q;
    TEST_ASSERT_EQUAL_UINT32(0, q.count());
}

void test_locked_enqueue_and_dequeue()
{
    LockedRenderCommandQueue q;
    TEST_ASSERT_TRUE(q.enqueue(makeBatch(4)));
    TEST_ASSERT_EQUAL_UINT32(4, q.count());

    RenderCommandBatch out;
    TEST_ASSERT_TRUE(q.tryDequeue(out));
    TEST_ASSERT_EQUAL_UINT32(4, out.size());
    TEST_ASSERT_EQUAL_UINT32(0, q.count());
}

void test_locked_rejects_empty_batch()
{
    LockedRenderCommandQueue q;
    RenderCommandBatch empty;
    TEST_ASSERT_FALSE(q.enqueue(std::move(empty)));
}

void test_locked_respects_capacity()
{
    LockedRenderCommandQueue q(4);
    TEST_ASSERT_TRUE(q.enqueue(makeBatch(2)));
    TEST_ASSERT_TRUE(q.enqueue(makeBatch(2)));
    TEST_ASSERT_FALSE(q.enqueue(makeBatch(1)));
}

void test_locked_fifo_ordering()
{
    LockedRenderCommandQueue q(32);
    (void)q.enqueue(makeBatch(1));
    (void)q.enqueue(makeBatch(2));
    (void)q.enqueue(makeBatch(3));

    RenderCommandBatch out;
    (void)q.tryDequeue(out);
    TEST_ASSERT_EQUAL_UINT32(1, out.size());
    (void)q.tryDequeue(out);
    TEST_ASSERT_EQUAL_UINT32(2, out.size());
    (void)q.tryDequeue(out);
    TEST_ASSERT_EQUAL_UINT32(3, out.size());
}

void test_locked_clear_resets()
{
    LockedRenderCommandQueue q;
    (void)q.enqueue(makeBatch(2));
    q.clear();
    TEST_ASSERT_EQUAL_UINT32(0, q.count());
    RenderCommandBatch out;
    TEST_ASSERT_FALSE(q.tryDequeue(out));
}

void test_locked_concurrent_producer_consumer()
{
    // One producer thread enqueues batches; the main thread dequeues them.
    // Verifies that concurrent access does not corrupt the queue state.
    static constexpr std::size_t BatchesToSend = 50;

    LockedRenderCommandQueue q(BatchesToSend * 2);
    std::atomic<std::size_t> producedCount{0};

    std::thread producer(
        [&q, &producedCount]()
        {
            for (std::size_t i = 0; i < BatchesToSend; ++i)
            {
                while (!q.enqueue(makeBatch(1)))
                {
                    std::this_thread::yield();
                }
                ++producedCount;
            }
        });

    std::size_t consumedCount = 0;
    while (consumedCount < BatchesToSend)
    {
        RenderCommandBatch out;
        if (q.tryDequeue(out))
        {
            ++consumedCount;
        }
        else
        {
            std::this_thread::yield();
        }
    }

    producer.join();

    TEST_ASSERT_EQUAL_UINT32(BatchesToSend, producedCount.load());
    TEST_ASSERT_EQUAL_UINT32(BatchesToSend, consumedCount);
    TEST_ASSERT_EQUAL_UINT32(0, q.count());
}

} // namespace

int run_test_a4_render_command_queue()
{
    UNITY_BEGIN();

    RUN_TEST(test_in_memory_empty_on_construction);
    RUN_TEST(test_in_memory_enqueue_and_dequeue_single_batch);
    RUN_TEST(test_in_memory_dequeue_empty_returns_false);
    RUN_TEST(test_in_memory_rejects_empty_batch);
    RUN_TEST(test_in_memory_respects_capacity);
    RUN_TEST(test_in_memory_fifo_ordering);
    RUN_TEST(test_in_memory_clear_resets_count);

    RUN_TEST(test_locked_empty_on_construction);
    RUN_TEST(test_locked_enqueue_and_dequeue);
    RUN_TEST(test_locked_rejects_empty_batch);
    RUN_TEST(test_locked_respects_capacity);
    RUN_TEST(test_locked_fifo_ordering);
    RUN_TEST(test_locked_clear_resets);
    RUN_TEST(test_locked_concurrent_producer_consumer);

    return UNITY_END();
}
