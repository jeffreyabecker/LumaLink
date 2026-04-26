#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include "Logger.h"

using lumalink::LogEvent;
using lumalink::Logger;
using lumalink::LogLevel;

namespace
{

int sinkInvocationCount = 0;
LogEvent lastEvent{};

void recordSink(const LogEvent& event)
{
    sinkInvocationCount += 1;
    lastEvent = event;
}

} // namespace

static void localSetUp()
{
    sinkInvocationCount = 0;
    lastEvent = {};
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

void test_logger_applies_explicit_source_to_formatted_messages()
{
    Logger logger({});

    logger.setSource("core.test");
    logger.setSink(recordSink);
    logger.info("message {}", 7);

    TEST_ASSERT_EQUAL_UINT32(1, sinkInvocationCount);
    TEST_ASSERT_EQUAL_STRING("core.test", std::string(lastEvent.source).c_str());
    TEST_ASSERT_EQUAL_STRING("message 7", lastEvent.message.c_str());
}

void test_logger_accepts_deferred_message_with_explicit_context()
{
    Logger logger({});

    logger.setSource("core.test");
    logger.setSink(recordSink);
    logger.warn(
        []()
        {
            return lumalink::DeferredLogMessageWithContext{
                "deferred message",
                {"segment:1", "effect:fill"},
            };
        });

    TEST_ASSERT_EQUAL_UINT32(1, sinkInvocationCount);
    TEST_ASSERT_EQUAL_STRING("core.test", std::string(lastEvent.source).c_str());
    TEST_ASSERT_EQUAL_STRING("deferred message", lastEvent.message.c_str());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_nil_log_sink_does_not_invoke_record_sink);
    RUN_TEST(test_logger_applies_explicit_source_to_formatted_messages);
    RUN_TEST(test_logger_accepts_deferred_message_with_explicit_context);
    return UNITY_END();
}

int run_test_a8_logger()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}