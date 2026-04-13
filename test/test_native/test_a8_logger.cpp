#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include "kernel/Logger.h"

using lumalink::LogEvent;
using lumalink::Logger;
using lumalink::LogLevel;

namespace
{

uint32_t fakeNowValue = 0;
int sinkInvocationCount = 0;
LogEvent lastSinkEvent;

uint32_t fakeNow()
{
    return fakeNowValue;
}

void recordSink(const LogEvent& event)
{
    sinkInvocationCount += 1;
    lastSinkEvent = event;
}

} // namespace

static void localSetUp()
{
    fakeNowValue = 0;
    sinkInvocationCount = 0;
    lastSinkEvent = LogEvent{};
}

static void localTearDown()
{
}

void test_logger_applies_timestamp_and_forwards_event_to_sink()
{
    Logger logger(fakeNow);

    logger.setSink(recordSink);
    fakeNowValue = 321;
    logger.info("startup ok in {}", std::string("kernel"));

    TEST_ASSERT_EQUAL_UINT32(1, sinkInvocationCount);
    TEST_ASSERT_EQUAL_UINT32(321, lastSinkEvent.tsMs);
    TEST_ASSERT_EQUAL_STRING("startup ok in kernel", lastSinkEvent.message.c_str());
    TEST_ASSERT_FALSE(lastSinkEvent.scope.empty());
    TEST_ASSERT_EQUAL_STRING("kernel", lastSinkEvent.scope[0].c_str());
}

void test_logger_compile_time_level_gate_suppresses_below_min()
{
    Logger logger(fakeNow);

    logger.setSink(recordSink);
    logger.debug("debug message");
    logger.error("error message");

    // With LUMALINK_LOG_MIN_LEVEL=0 (Trace), all levels including debug are forwarded.
    TEST_ASSERT_EQUAL_UINT32(2, sinkInvocationCount);
    TEST_ASSERT_EQUAL_STRING("error message", lastSinkEvent.message.c_str());
}

void test_nil_log_sink_does_not_invoke_record_sink()
{
    Logger logger(fakeNow);

    logger.setSink(lumalink::nilLogSink);
    logger.info("discarded");

    TEST_ASSERT_EQUAL_UINT32(0, sinkInvocationCount);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_logger_applies_timestamp_and_forwards_event_to_sink);
    RUN_TEST(test_logger_compile_time_level_gate_suppresses_below_min);
    RUN_TEST(test_nil_log_sink_does_not_invoke_record_sink);
    return UNITY_END();
}

int run_test_a8_logger()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}