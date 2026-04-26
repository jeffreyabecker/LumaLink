#include "ConsolidatedNativeSuite.h"

#include <string>
#include <vector>

#include <unity.h>

#include "Logger.h"
#include "LoggerFactory.h"

using lumalink::LogEvent;
using lumalink::Logger;
using lumalink::LoggerFactory;
using lumalink::LogLevel;

namespace
{

int sinkInvocationCount = 0;
LogEvent lastEvent{};

void recordSink(LogEvent& event)
{
    sinkInvocationCount += 1;
    lastEvent = event;
}

void discardSink(LogEvent&)
{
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
    Logger logger("core.test", discardSink);
    logger.log(LogEvent{.level = LogLevel::Info, .message = "discarded"});

    TEST_ASSERT_EQUAL_UINT32(0, sinkInvocationCount);
}

void test_logger_applies_explicit_source_to_formatted_messages()
{
    Logger logger("core.test", recordSink);

    logger.log<LogLevel::Info>("message {}", 7);

    TEST_ASSERT_EQUAL_UINT32(1, sinkInvocationCount);
    TEST_ASSERT_EQUAL_STRING("core.test", std::string(lastEvent.source).c_str());
    TEST_ASSERT_EQUAL_STRING("message 7", lastEvent.message.c_str());
}

void test_logger_accepts_deferred_message_factory()
{
    Logger logger("core.test", recordSink);

    logger.logIf<LogLevel::Warn>(
        []()
        {
            return std::string{"deferred message"};
        });

    TEST_ASSERT_EQUAL_UINT32(1, sinkInvocationCount);
    TEST_ASSERT_EQUAL_STRING("core.test", std::string(lastEvent.source).c_str());
    TEST_ASSERT_EQUAL_STRING("deferred message", lastEvent.message.c_str());
}

void test_logger_factory_fans_out_to_multiple_sinks_in_registration_order()
{
    LoggerFactory factory;
    Logger logger = factory.createLogger("core.test");
    std::vector<std::string> received;

    factory.addSink(lumalink::LoggerSinkEntry{
        .name = "first",
        .callback = [&received](LogEvent& event) { received.push_back("first:" + event.message); },
    });
    factory.addSink(lumalink::LoggerSinkEntry{
        .name = "second",
        .callback = [&received](LogEvent& event) { received.push_back("second:" + event.message); },
    });

    logger.log<LogLevel::Info>("fanout");

    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(received.size()));
    TEST_ASSERT_EQUAL_STRING("first:fanout", received[0].c_str());
    TEST_ASSERT_EQUAL_STRING("second:fanout", received[1].c_str());
}

void test_logger_factory_applies_per_sink_source_filtering()
{
    LoggerFactory factory;
    Logger noisyLogger = factory.createLogger("core.noisy");
    Logger quietLogger = factory.createLogger("core.quiet");
    std::vector<std::string> received;

    factory.addSink(lumalink::LoggerSinkEntry{
        .name = "filtered",
        .callback = [&received](LogEvent& event) { received.push_back(std::string(event.source)); },
        .filter = [](const LogEvent& event)
                  {
                      return event.source != "core.noisy" || event.level >= LogLevel::Error;
                  },
    });

    noisyLogger.log<LogLevel::Warn>("suppressed");
    quietLogger.log<LogLevel::Warn>("accepted");
    noisyLogger.log<LogLevel::Error>("accepted");

    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(received.size()));
    TEST_ASSERT_EQUAL_STRING("core.quiet", received[0].c_str());
    TEST_ASSERT_EQUAL_STRING("core.noisy", received[1].c_str());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_nil_log_sink_does_not_invoke_record_sink);
    RUN_TEST(test_logger_applies_explicit_source_to_formatted_messages);
    RUN_TEST(test_logger_accepts_deferred_message_factory);
    RUN_TEST(test_logger_factory_fans_out_to_multiple_sinks_in_registration_order);
    RUN_TEST(test_logger_factory_applies_per_sink_source_filtering);
    return UNITY_END();
}

int run_test_a8_logger()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}