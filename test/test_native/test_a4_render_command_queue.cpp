#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <atomic>
#include <thread>
#include <vector>

#include "platform/native/NativeThreadSafeQueue.h"
#include "platform/native/InMemoryRenderCommandQueue.h"
#include "platform/native/LockedRenderCommandQueue.h"
#include "render/RenderCommand.h"

using lumalink::InMemoryRenderCommandQueue;
using lumalink::IRenderCommandQueue;
using lumalink::LockedRenderCommandQueue;
using lumalink::NativeThreadSafeQueue;
using lumalink::DeleteOutputRenderCommand;
using lumalink::RenderCommandBatch;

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

// ── NativeThreadSafeQueue<RenderCommandBatch> ───────────────────────────────

void test_native_thread_safe_queue_empty_on_construction()
{
    NativeThreadSafeQueue<RenderCommandBatch> q(4);
    TEST_ASSERT_EQUAL_UINT32(0, q.count());
    TEST_ASSERT_FALSE(q.isShutdown());
}

void test_native_thread_safe_queue_enqueue_and_dequeue_single_batch()
{
    NativeThreadSafeQueue<RenderCommandBatch> q(4);
    RenderCommandBatch batch = makeBatch(3);
    TEST_ASSERT_TRUE(q.enqueue(std::move(batch)));
    TEST_ASSERT_EQUAL_UINT32(1, q.count());

    RenderCommandBatch dequeued;
    TEST_ASSERT_TRUE(q.tryDequeue(dequeued));
    TEST_ASSERT_EQUAL_UINT32(3, dequeued.size());
    TEST_ASSERT_EQUAL_UINT32(0, q.count());
}

void test_native_thread_safe_queue_dequeue_empty_returns_false()
{
    NativeThreadSafeQueue<RenderCommandBatch> q(4);
    RenderCommandBatch out;
    TEST_ASSERT_FALSE(q.tryDequeue(out));
}

void test_native_thread_safe_queue_accepts_empty_batch()
{
    NativeThreadSafeQueue<RenderCommandBatch> q(2);
    RenderCommandBatch empty;
    TEST_ASSERT_TRUE(q.enqueue(std::move(empty)));
    TEST_ASSERT_EQUAL_UINT32(1, q.count());

    RenderCommandBatch out;
    TEST_ASSERT_TRUE(q.tryDequeue(out));
    TEST_ASSERT_EQUAL_UINT32(0, out.size());
}

void test_native_thread_safe_queue_respects_entry_capacity()
{
    NativeThreadSafeQueue<RenderCommandBatch> q(2);
    TEST_ASSERT_TRUE(q.enqueue(makeBatch(2)));
    TEST_ASSERT_TRUE(q.enqueue(makeBatch(2)));
    TEST_ASSERT_FALSE(q.enqueue(makeBatch(1)));
}

void test_native_thread_safe_queue_fifo_ordering()
{
    NativeThreadSafeQueue<RenderCommandBatch> q(8);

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

void test_native_thread_safe_queue_clear_resets_count()
{
    NativeThreadSafeQueue<RenderCommandBatch> q(4);
    (void)q.enqueue(makeBatch(2));
    (void)q.enqueue(makeBatch(2));
    q.clear();
    TEST_ASSERT_EQUAL_UINT32(0, q.count());

    RenderCommandBatch out;
    TEST_ASSERT_FALSE(q.tryDequeue(out));
}

void test_native_thread_safe_queue_shutdown_rejects_future_enqueue_and_allows_drain()
{
    NativeThreadSafeQueue<RenderCommandBatch> q(4);
    TEST_ASSERT_TRUE(q.enqueue(makeBatch(2)));
    TEST_ASSERT_TRUE(q.enqueue(makeBatch(1)));

    q.shutdown();

    TEST_ASSERT_TRUE(q.isShutdown());
    TEST_ASSERT_FALSE(q.enqueue(makeBatch(1)));
    TEST_ASSERT_EQUAL_UINT32(2, q.count());

    RenderCommandBatch out;
    TEST_ASSERT_TRUE(q.tryDequeue(out));
    TEST_ASSERT_EQUAL_UINT32(2, out.size());
    TEST_ASSERT_TRUE(q.tryDequeue(out));
    TEST_ASSERT_EQUAL_UINT32(1, out.size());
    TEST_ASSERT_FALSE(q.tryDequeue(out));
}

void test_native_thread_safe_queue_preserves_command_ownership_across_batch_handoff()
{
    NativeThreadSafeQueue<RenderCommandBatch> q(2);

    RenderCommandBatch batch;
    batch.push_back(std::make_unique<DeleteOutputRenderCommand>("main"));

    TEST_ASSERT_TRUE(q.enqueue(std::move(batch)));

    RenderCommandBatch out;
    TEST_ASSERT_TRUE(q.tryDequeue(out));
    TEST_ASSERT_EQUAL_UINT32(1, out.size());
    TEST_ASSERT_NOT_NULL(out.front().get());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(lumalink::RenderCommandType::DeleteOutput),
                          static_cast<int>(out.front()->typeCode()));

    const auto* deleteCommand = static_cast<const DeleteOutputRenderCommand*>(out.front().get());
    TEST_ASSERT_EQUAL_STRING("main", deleteCommand->outputKey.c_str());
}

// ── Compatibility aliases ───────────────────────────────────────────────────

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
    TEST_ASSERT_EQUAL_UINT32(1, q.count());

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

void test_in_memory_accepts_empty_batch()
{
    InMemoryRenderCommandQueue q;
    RenderCommandBatch empty;
    TEST_ASSERT_TRUE(q.enqueue(std::move(empty)));
    TEST_ASSERT_EQUAL_UINT32(1, q.count());
}

void test_in_memory_respects_entry_capacity()
{
    InMemoryRenderCommandQueue q(2);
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
    TEST_ASSERT_EQUAL_UINT32(1, q.count());

    RenderCommandBatch out;
    TEST_ASSERT_TRUE(q.tryDequeue(out));
    TEST_ASSERT_EQUAL_UINT32(4, out.size());
    TEST_ASSERT_EQUAL_UINT32(0, q.count());
}

void test_locked_accepts_empty_batch()
{
    LockedRenderCommandQueue q;
    RenderCommandBatch empty;
    TEST_ASSERT_TRUE(q.enqueue(std::move(empty)));
}

void test_locked_respects_entry_capacity()
{
    LockedRenderCommandQueue q(2);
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
    RUN_TEST(test_in_memory_accepts_empty_batch);
    RUN_TEST(test_in_memory_respects_entry_capacity);
    RUN_TEST(test_in_memory_fifo_ordering);
    RUN_TEST(test_in_memory_clear_resets_count);

    RUN_TEST(test_native_thread_safe_queue_empty_on_construction);
    RUN_TEST(test_native_thread_safe_queue_enqueue_and_dequeue_single_batch);
    RUN_TEST(test_native_thread_safe_queue_dequeue_empty_returns_false);
    RUN_TEST(test_native_thread_safe_queue_accepts_empty_batch);
    RUN_TEST(test_native_thread_safe_queue_respects_entry_capacity);
    RUN_TEST(test_native_thread_safe_queue_fifo_ordering);
    RUN_TEST(test_native_thread_safe_queue_clear_resets_count);
    RUN_TEST(test_native_thread_safe_queue_shutdown_rejects_future_enqueue_and_allows_drain);
    RUN_TEST(test_native_thread_safe_queue_preserves_command_ownership_across_batch_handoff);

    RUN_TEST(test_locked_empty_on_construction);
    RUN_TEST(test_locked_enqueue_and_dequeue);
    RUN_TEST(test_locked_accepts_empty_batch);
    RUN_TEST(test_locked_respects_entry_capacity);
    RUN_TEST(test_locked_fifo_ordering);
    RUN_TEST(test_locked_clear_resets);
    RUN_TEST(test_locked_concurrent_producer_consumer);

    return UNITY_END();
}
