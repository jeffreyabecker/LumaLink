#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <memory>
#include <string>
#include <vector>

#include "Tasks.h"

using lumalink::IRuntime;
using lumalink::KernelTaskRegistration;
using lumalink::TaskContext;
using lumalink::Tasks;

namespace
{

class FakeTaskRuntime final : public IRuntime
{
  public:
    explicit FakeTaskRuntime(const TickCount tickBase = 0) : tickBase_(tickBase)
    {
    }

    bool start(KernelTaskRegistration& task) override
    {
        startedTasks.push_back(task.name);
        task.started = true;
        task.nativeHandle = this;
        return true;
    }

    TickCount currentTickCount() const override
    {
        return tickBase_;
    }

    TickCount millisecondsToTicks(const uint32_t milliseconds) const override
    {
        return milliseconds;
    }

    void delay(TickCount) const override
    {
    }

    void yield() const override
    {
    }

    void delayUntil(TickCount& lastWakeTime, TickCount periodTicks) const override
    {
        lastWakeTime += periodTicks;
    }

    void requestStop() override
    {
        ++requestStopCalls;
    }

    void join() override
    {
        ++joinCalls;
    }

    void abort(std::string_view) override
    {
        ++abortCalls;
    }

    lumalink::RuntimeControlSnapshot getRuntimeControlSnapshot() const override
    {
        return lumalink::RuntimeControlSnapshot{};
    }

    bool requestOrderlyShutdown() override
    {
        return false;
    }

    bool requestReboot() override
    {
        return false;
    }

    std::unique_ptr<lumalink::ThreadSafeQueue<lumalink::RenderCommandBatch>> createRenderCommandQueue() override
    {
        return {};
    }

    std::vector<std::string> startedTasks{};
    int requestStopCalls = 0;
    int joinCalls = 0;
    int abortCalls = 0;

  private:
    TickCount tickBase_ = 0;
};

void test_tasks_registers_before_start_and_starts_registered_tasks()
{
    FakeTaskRuntime runtime;
    Tasks tasks(&runtime);

    TEST_ASSERT_TRUE(tasks.registerTask("alpha", "owner", [](TaskContext&) {}));
    TEST_ASSERT_TRUE(tasks.registerTask("beta", "owner", [](TaskContext&) {}));
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(tasks.registrations().size()));

    TEST_ASSERT_TRUE(tasks.startAll());
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(runtime.startedTasks.size()));
    TEST_ASSERT_TRUE(tasks.isTaskStarted("alpha"));
    TEST_ASSERT_TRUE(tasks.isTaskStarted("beta"));
}

void test_tasks_rejects_registration_after_start_all()
{
    FakeTaskRuntime runtime;
    Tasks tasks(&runtime);

    TEST_ASSERT_TRUE(tasks.registerTask("alpha", "owner", [](TaskContext&) {}));
    TEST_ASSERT_TRUE(tasks.startAll());

    TEST_ASSERT_FALSE(tasks.registerTask("beta", "owner", [](TaskContext&) {}));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(tasks.registrations().size()));
    TEST_ASSERT_FALSE(tasks.hasTask("beta"));
}

void test_tasks_rejects_duplicate_names_before_start()
{
    FakeTaskRuntime runtime;
    Tasks tasks(&runtime);

    TEST_ASSERT_TRUE(tasks.registerTask("alpha", "owner", [](TaskContext&) {}));
    TEST_ASSERT_FALSE(tasks.registerTask("alpha", "owner", [](TaskContext&) {}));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(tasks.registrations().size()));
}

void test_tasks_unregister_pending_by_owner_before_start_removes_owned_tasks()
{
    FakeTaskRuntime runtime;
    Tasks tasks(&runtime);

    TEST_ASSERT_TRUE(tasks.registerTask("alpha", "owner-a", [](TaskContext&) {}));
    TEST_ASSERT_TRUE(tasks.registerTask("beta", "owner-b", [](TaskContext&) {}));

    TEST_ASSERT_TRUE(tasks.unregisterPendingByOwner("owner-a"));
    TEST_ASSERT_FALSE(tasks.hasTask("alpha"));
    TEST_ASSERT_TRUE(tasks.hasTask("beta"));
}

void test_tasks_rejects_unregister_pending_by_owner_after_start()
{
    FakeTaskRuntime runtime;
    Tasks tasks(&runtime);

    TEST_ASSERT_TRUE(tasks.registerTask("alpha", "owner-a", [](TaskContext&) {}));
    TEST_ASSERT_TRUE(tasks.registerTask("beta", "owner-b", [](TaskContext&) {}));
    TEST_ASSERT_TRUE(tasks.startAll());

    TEST_ASSERT_FALSE(tasks.unregisterPendingByOwner("owner-a"));
    TEST_ASSERT_TRUE(tasks.hasTask("alpha"));
    TEST_ASSERT_TRUE(tasks.hasTask("beta"));
}

void test_tasks_request_stop_sets_task_context_flag_and_calls_runtime()
{
    FakeTaskRuntime runtime;
    Tasks tasks(&runtime);

    TEST_ASSERT_TRUE(tasks.registerTask("alpha", "owner", [](TaskContext&) {}));
    TEST_ASSERT_TRUE(tasks.startAll());

    tasks.requestStop();

    TEST_ASSERT_EQUAL_INT(1, runtime.requestStopCalls);
    TEST_ASSERT_TRUE(tasks.registrations()[0].taskContext->stopRequested());
}

void test_tasks_join_delegates_to_active_runtime()
{
    FakeTaskRuntime runtime;
    Tasks tasks(&runtime);

    TEST_ASSERT_TRUE(tasks.registerTask("alpha", "owner", [](TaskContext&) {}));
    TEST_ASSERT_TRUE(tasks.startAll());

    tasks.join();

    TEST_ASSERT_EQUAL_INT(1, runtime.joinCalls);
}

void test_tasks_ignores_runtime_rebinding_after_start()
{
    FakeTaskRuntime firstRuntime(17);
    FakeTaskRuntime secondRuntime(99);
    Tasks tasks(&firstRuntime);

    TEST_ASSERT_TRUE(tasks.registerTask("alpha", "owner", [](TaskContext&) {}));
    TEST_ASSERT_EQUAL_UINT32(17, tasks.registrations()[0].taskContext->currentTickCount());
    TEST_ASSERT_TRUE(tasks.startAll());

    tasks.setRuntime(&secondRuntime);
    tasks.requestStop();
    tasks.join();

    TEST_ASSERT_EQUAL_INT(1, firstRuntime.requestStopCalls);
    TEST_ASSERT_EQUAL_INT(1, firstRuntime.joinCalls);
    TEST_ASSERT_EQUAL_INT(0, secondRuntime.requestStopCalls);
    TEST_ASSERT_EQUAL_INT(0, secondRuntime.joinCalls);
    TEST_ASSERT_EQUAL_UINT32(17, tasks.registrations()[0].taskContext->currentTickCount());
}

} // namespace

int run_test_a4_tasks()
{
    UNITY_BEGIN();

    RUN_TEST(test_tasks_registers_before_start_and_starts_registered_tasks);
    RUN_TEST(test_tasks_rejects_registration_after_start_all);
    RUN_TEST(test_tasks_rejects_duplicate_names_before_start);
    RUN_TEST(test_tasks_unregister_pending_by_owner_before_start_removes_owned_tasks);
    RUN_TEST(test_tasks_rejects_unregister_pending_by_owner_after_start);
    RUN_TEST(test_tasks_request_stop_sets_task_context_flag_and_calls_runtime);
    RUN_TEST(test_tasks_join_delegates_to_active_runtime);
    RUN_TEST(test_tasks_ignores_runtime_rebinding_after_start);

    return UNITY_END();
}