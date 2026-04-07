#include "../support/include/ConsolidatedNativeSuite.h"

#include <array>

#include <unity.h>

#include "observability/Logger.h"

using LumaLink::LogEvent;
using LumaLink::Logger;
using LumaLink::LogLevel;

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

void test_logger_keeps_owned_event_data_and_applies_timestamp()
{
    Logger logger(fakeNow, 4);
    std::array<LogEvent, 4> snapshot{};
    std::string message = "startup ok";
    std::string scope = "kernel";

    fakeNowValue = 321;
    logger.log(LogEvent{
        .correlationId = 7,
        .level = LogLevel::Info,
        .message = message,
        .scope = scope,
        .tsMs = 0,
    });
    message = "mutated";
    scope = "changed";

    const std::size_t copied = logger.snapshot(snapshot);
    TEST_ASSERT_EQUAL_UINT32(1, copied);
    TEST_ASSERT_EQUAL_UINT32(321, snapshot[0].tsMs);
    TEST_ASSERT_EQUAL_UINT32(7, snapshot[0].correlationId);
    TEST_ASSERT_EQUAL_STRING("startup ok", snapshot[0].message.c_str());
    TEST_ASSERT_TRUE(snapshot[0].scope.has_value());
    TEST_ASSERT_EQUAL_STRING("kernel", snapshot[0].scope->c_str());
}

void test_logger_overwrites_oldest_entry_when_ring_is_full()
{
    Logger logger(fakeNow, 3);
    std::array<LogEvent, 3> snapshot{};

    logger.info("first", std::string("scope"));
    logger.warn("second", std::string("scope"));
    logger.error("third", std::string("scope"));
    logger.critical("fourth", std::string("scope"));

    const std::size_t copied = logger.snapshot(snapshot);
    TEST_ASSERT_EQUAL_UINT32(3, copied);
    TEST_ASSERT_EQUAL_UINT32(4, logger.totalCount());
    TEST_ASSERT_EQUAL_UINT32(1, logger.droppedCount());
    TEST_ASSERT_EQUAL_STRING("second", snapshot[0].message.c_str());
    TEST_ASSERT_EQUAL_STRING("third", snapshot[1].message.c_str());
    TEST_ASSERT_EQUAL_STRING("fourth", snapshot[2].message.c_str());
}

void test_logger_filters_by_level_and_invokes_sink_for_recorded_events()
{
    Logger logger(fakeNow, 4);

    logger.setMinLevel(LogLevel::Warn);
    logger.setSink(recordSink);
    logger.info("suppressed", std::string("test"));
    logger.error("forwarded", std::string("test"), 11);

    TEST_ASSERT_EQUAL_UINT32(1, logger.size());
    TEST_ASSERT_EQUAL_UINT32(1, sinkInvocationCount);
    TEST_ASSERT_EQUAL_STRING("forwarded", lastSinkEvent.message.c_str());
    TEST_ASSERT_EQUAL_UINT32(11, lastSinkEvent.correlationId);
    TEST_ASSERT_EQUAL_UINT32(1, logger.countForLevel(LogLevel::Error));
    TEST_ASSERT_EQUAL_UINT32(0, logger.countForLevel(LogLevel::Info));
}

void test_nil_log_sink_discards_events_without_side_effects()
{
    Logger logger(fakeNow, 4);

    logger.setSink(LumaLink::nilLogSink);
    logger.info("discarded", std::string("test"), 55);

    TEST_ASSERT_EQUAL_UINT32(1, logger.size());
    TEST_ASSERT_EQUAL_UINT32(0, sinkInvocationCount);
    TEST_ASSERT_EQUAL_UINT32(1, logger.countForLevel(LogLevel::Info));
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_logger_keeps_owned_event_data_and_applies_timestamp);
    RUN_TEST(test_logger_overwrites_oldest_entry_when_ring_is_full);
    RUN_TEST(test_logger_filters_by_level_and_invokes_sink_for_recorded_events);
    RUN_TEST(test_nil_log_sink_discards_events_without_side_effects);
    return UNITY_END();
}

int run_test_a8_logger()
{
    return LumaLink::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}