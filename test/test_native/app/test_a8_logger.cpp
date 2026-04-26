#include "ConsolidatedNativeSuite.h"

#include <memory>
#include <string>
#include <vector>

#include <unity.h>

#include "Logger.h"
#include "LoggerFactory.h"

using lumalink::LogEvent;
using lumalink::Logger;
using lumalink::LoggerFactory;
using lumalink::LogLevel;
using lumalink::RetainedLogSink;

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

void test_logger_factory_fans_out_to_multiple_sinks_in_registration_order()
{
    LoggerFactory factory({});
    Logger logger = factory.create("core.test");
    std::vector<std::string> received;

    factory.addSink(lumalink::LoggerSinkRegistration{
        .name = "first",
        .sink = [&received](const LogEvent& event) { received.push_back("first:" + event.message); },
    });
    factory.addSink(lumalink::LoggerSinkRegistration{
        .name = "second",
        .sink = [&received](const LogEvent& event) { received.push_back("second:" + event.message); },
    });

    logger.info("fanout");

    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(received.size()));
    TEST_ASSERT_EQUAL_STRING("first:fanout", received[0].c_str());
    TEST_ASSERT_EQUAL_STRING("second:fanout", received[1].c_str());
}

void test_logger_factory_applies_per_sink_source_filtering()
{
    LoggerFactory factory({});
    Logger noisyLogger = factory.create("core.noisy");
    Logger quietLogger = factory.create("core.quiet");
    std::vector<std::string> received;

    const LoggerFactory::SinkId sinkId = factory.addSink(lumalink::LoggerSinkRegistration{
        .name = "filtered",
        .sink = [&received](const LogEvent& event) { received.push_back(std::string(event.source)); },
    });
    TEST_ASSERT_TRUE(factory.setSourceMinLevel(sinkId, "core.noisy", LogLevel::Error));

    noisyLogger.warn("suppressed");
    quietLogger.warn("accepted");
    noisyLogger.error("accepted");

    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(received.size()));
    TEST_ASSERT_EQUAL_STRING("core.quiet", received[0].c_str());
    TEST_ASSERT_EQUAL_STRING("core.noisy", received[1].c_str());
}

void test_retained_log_sink_keeps_recent_events()
{
    LoggerFactory factory({});
    Logger logger = factory.create("core.test");
    std::shared_ptr<RetainedLogSink> retained = factory.createRetainedSink(2);

    factory.addRetainedSink(retained, "retained");
    logger.info("one");
    logger.warn("two");
    logger.error("three");

    const std::vector<lumalink::RetainedLogEvent> snapshot = retained->snapshot();
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(snapshot.size()));
    TEST_ASSERT_EQUAL_STRING("two", snapshot[0].message.c_str());
    TEST_ASSERT_EQUAL_STRING("three", snapshot[1].message.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(retained->droppedCount()));
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_nil_log_sink_does_not_invoke_record_sink);
    RUN_TEST(test_logger_applies_explicit_source_to_formatted_messages);
    RUN_TEST(test_logger_accepts_deferred_message_with_explicit_context);
    RUN_TEST(test_logger_factory_fans_out_to_multiple_sinks_in_registration_order);
    RUN_TEST(test_logger_factory_applies_per_sink_source_filtering);
    RUN_TEST(test_retained_log_sink_keeps_recent_events);
    return UNITY_END();
}

int run_test_a8_logger()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}