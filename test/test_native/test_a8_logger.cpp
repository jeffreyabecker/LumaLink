#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include "Logger.h"

using lumalink::LogEvent;
using lumalink::Logger;
using lumalink::LogLevel;

namespace
{

int sinkInvocationCount = 0;

void recordSink(const LogEvent& event)
{
    sinkInvocationCount += 1;
    (void)event;
}

} // namespace

static void localSetUp()
{
    sinkInvocationCount = 0;
}

static void localTearDown()
{
}

void test_nil_log_sink_does_not_invoke_record_sink()
{
    Logger logger({});

    logger.setSink(lumalink::nilLogSink);
    logger.log(LogEvent{.level = LogLevel::Info, .message = "discarded"});

    TEST_ASSERT_EQUAL_UINT32(0, sinkInvocationCount);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_nil_log_sink_does_not_invoke_record_sink);
    return UNITY_END();
}

int run_test_a8_logger()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}