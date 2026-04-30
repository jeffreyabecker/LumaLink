#include "ConsolidatedNativeSuite.h"

#include <iostream>
#include <ostream>
#include <string>
#include <vector>

#include <unity.h>

#include "Logger.h"
#include "modules/native_runtime/firmware/logging/NativeLoggerConfigParser.h"
#include "modules/native_runtime/firmware/logging/NativeLoggerRegistry.h"
#include "modules/native_runtime/firmware/logging/NativeLoggers.h"
#include "logging/LoggerFactory.h"
#include "logging/LoggerRegistry.h"

using lumalink::LogEvent;
using lumalink::Logger;
using lumalink::LogLevel;
using lumalink::logging::BasicFormatter;
using lumalink::logging::FormatterDefinition;
using lumalink::logging::parseLogLevel;
using lumalink::native_runtime::logging::NativeLoggerConfigParser;
using lumalink::native_runtime::logging::NativeLoggerRegistry;
using lumalink::native_runtime::logging::StreamEmitterDefinition;

namespace
{

class CaptureEmitter final : public lumalink::logging::IEmitLogMessages
{
  public:
    explicit CaptureEmitter(std::vector<std::string>* received) : received_(received) {}

    void emit(const std::string& message, const lumalink::logging::EmitterDefinition* definition) const override
    {
        if (received_ == nullptr)
        {
            return;
        }

        const std::string emitterName = definition != nullptr ? definition->name : std::string("unknown");
        received_->push_back(emitterName + ":" + message);
    }

    std::string_view type() const override { return "capture"; }

  private:
    std::vector<std::string>* received_;
};

class CaptureFormatter final : public lumalink::logging::IFormatLogMessages
{
  public:
    std::string format(const LogEvent& event, const lumalink::logging::FormatterDefinition* definition) const override
    {
        const std::string formatterName = definition != nullptr ? definition->name : std::string("unknown");
        return formatterName + ":" + event.message;
    }

    std::string_view type() const override { return "capture"; }
};

class CountingFormatter final : public lumalink::logging::IFormatLogMessages
{
  public:
    explicit CountingFormatter(int* invocationCount) : invocationCount_(invocationCount) {}

    std::string format(const LogEvent& event, const lumalink::logging::FormatterDefinition* definition) const override
    {
        (void)definition;

        if (invocationCount_ != nullptr)
        {
            *invocationCount_ += 1;
        }

        return event.message;
    }

    std::string_view type() const override { return "counting"; }

  private:
    int* invocationCount_;
};

class RegistryProbe final : public lumalink::logging::LoggerRegistry
{
  public:
    using LoggerRegistry::registerEmitterType;
    using LoggerRegistry::registerFormatterType;
};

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

    logger.logIf<LogLevel::Warn>([]() { return std::string{"deferred message"}; });

    TEST_ASSERT_EQUAL_UINT32(1, sinkInvocationCount);
    TEST_ASSERT_EQUAL_STRING("core.test", std::string(lastEvent.source).c_str());
    TEST_ASSERT_EQUAL_STRING("deferred message", lastEvent.message.c_str());
}

void test_parse_log_level_returns_info_for_unknown_values()
{
    TEST_ASSERT_EQUAL(static_cast<int>(LogLevel::Trace), static_cast<int>(parseLogLevel("trace")));
    TEST_ASSERT_EQUAL(static_cast<int>(LogLevel::Warn), static_cast<int>(parseLogLevel("warning")));
    TEST_ASSERT_EQUAL(static_cast<int>(LogLevel::Info), static_cast<int>(parseLogLevel("nope")));
    TEST_ASSERT_EQUAL(static_cast<int>(LogLevel::Info), static_cast<int>(parseLogLevel("")));
}

void test_basic_formatter_formats_level_source_and_message()
{
    BasicFormatter formatter;
    FormatterDefinition definition{.name = "default", .type = "basic"};

    const std::string formatted =
        formatter.format(LogEvent{.level = LogLevel::Error, .source = "core.test", .message = "boom"}, &definition);

    TEST_ASSERT_EQUAL_STRING("[ERROR] [core.test] boom", formatted.c_str());
}

void test_logger_registry_prevents_removing_default_named_entries()
{
    auto registry = lumalink::logging::LoggerRegistry::create();

    registry->removeEmitter("default");
    registry->removeFormatter("default");
    registry->removeLogger("default");

    TEST_ASSERT_TRUE(registry->emitters().find("default") != registry->emitters().end());
    TEST_ASSERT_TRUE(registry->formatters().find("default") != registry->formatters().end());
    TEST_ASSERT_TRUE(registry->sinks().find("default") != registry->sinks().end());
}

void test_registry_logger_factory_falls_back_to_default_emitter_and_formatter()
{
    auto registry = lumalink::logging::LoggerRegistry::create<RegistryProbe>();
    std::vector<std::string> received;

    registry->registerEmitterType(std::make_unique<CaptureEmitter>(&received));
    registry->registerFormatterType(std::make_unique<CaptureFormatter>());

    auto defaultEmitter = std::make_unique<lumalink::logging::EmitterDefinition>();
    defaultEmitter->name = "default";
    defaultEmitter->type = "capture";
    defaultEmitter->delimiter = "\n";
    registry->addOrReplaceEmitter(std::move(defaultEmitter));
    registry->addOrReplaceFormatter(std::make_unique<lumalink::logging::FormatterDefinition>(
        lumalink::logging::FormatterDefinition{.name = "default", .type = "capture"}));
    registry->addOrReplaceLogger(std::make_unique<lumalink::logging::LoggerDefinition>(
        lumalink::logging::LoggerDefinition{.name = "default",
                                            .level = lumalink::LogLevel::Trace,
                                            .emitter = "missing-emitter",
                                            .formatter = "missing-formatter"}));

    lumalink::logging::LoggerFactory factory;
    factory.configure(*registry);

    Logger logger = factory.createLogger("core.test");
    logger.log<LogLevel::Info>("fallback");

    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(received.size()));
    TEST_ASSERT_EQUAL_STRING("default:default:fallback", received[0].c_str());
}

void test_registry_logger_factory_keeps_configured_named_route_after_registry_removal()
{
    auto registry = lumalink::logging::LoggerRegistry::create<RegistryProbe>();
    std::vector<std::string> received;

    registry->registerEmitterType(std::make_unique<CaptureEmitter>(&received));
    registry->registerFormatterType(std::make_unique<CaptureFormatter>());

    auto defaultEmitter = std::make_unique<lumalink::logging::EmitterDefinition>();
    defaultEmitter->name = "default";
    defaultEmitter->type = "capture";
    defaultEmitter->delimiter = "\n";
    registry->addOrReplaceEmitter(std::move(defaultEmitter));

    auto renderEmitter = std::make_unique<lumalink::logging::EmitterDefinition>();
    renderEmitter->name = "render-emitter";
    renderEmitter->type = "capture";
    renderEmitter->delimiter = "\n";
    registry->addOrReplaceEmitter(std::move(renderEmitter));
    registry->addOrReplaceFormatter(std::make_unique<lumalink::logging::FormatterDefinition>(
        lumalink::logging::FormatterDefinition{.name = "default", .type = "capture"}));
    registry->addOrReplaceFormatter(std::make_unique<lumalink::logging::FormatterDefinition>(
        lumalink::logging::FormatterDefinition{.name = "render-formatter", .type = "capture"}));
    registry->addOrReplaceLogger(
        std::make_unique<lumalink::logging::LoggerDefinition>(lumalink::logging::LoggerDefinition{
            .name = "default", .level = lumalink::LogLevel::Trace, .emitter = "default", .formatter = "default"}));
    registry->addOrReplaceLogger(std::make_unique<lumalink::logging::LoggerDefinition>(
        lumalink::logging::LoggerDefinition{.name = "core.render",
                                            .level = lumalink::LogLevel::Trace,
                                            .emitter = "render-emitter",
                                            .formatter = "render-formatter"}));

    lumalink::logging::LoggerFactory factory;
    factory.configure(*registry);

    registry->removeLogger("core.render");
    registry->removeEmitter("render-emitter");
    registry->removeFormatter("render-formatter");

    Logger logger = factory.createLogger("core.render.loop");
    logger.log<LogLevel::Info>("configured-route");

    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(received.size()));
    TEST_ASSERT_EQUAL_STRING("render-emitter:render-formatter:configured-route", received[0].c_str());
}

void test_registry_logger_factory_uses_empty_formatter_for_nil_emitters()
{
    auto registry = lumalink::logging::LoggerRegistry::create<RegistryProbe>();
    int formatterInvocationCount = 0;

    registry->registerFormatterType(std::make_unique<CountingFormatter>(&formatterInvocationCount));
    auto nilEmitter = std::make_unique<lumalink::logging::EmitterDefinition>();
    nilEmitter->name = "default";
    nilEmitter->type = "nil";
    nilEmitter->delimiter = "\n";
    registry->addOrReplaceEmitter(std::move(nilEmitter));
    registry->addOrReplaceFormatter(std::make_unique<lumalink::logging::FormatterDefinition>(
        lumalink::logging::FormatterDefinition{.name = "default", .type = "counting"}));
    registry->addOrReplaceLogger(
        std::make_unique<lumalink::logging::LoggerDefinition>(lumalink::logging::LoggerDefinition{
            .name = "default", .level = lumalink::LogLevel::Trace, .emitter = "default", .formatter = "default"}));

    lumalink::logging::LoggerFactory factory;
    factory.configure(*registry);

    Logger logger = factory.createLogger("core.nil");
    logger.log<LogLevel::Info>("discarded");

    TEST_ASSERT_EQUAL_INT(0, formatterInvocationCount);
}

void test_native_logger_config_parser_populates_shared_named_definitions()
{
    auto registry = lumalink::logging::LoggerRegistry::create<NativeLoggerRegistry>();
    NativeLoggerConfigParser parser;

    const std::string payload = R"json({
        "emitters": {
            "default": {
                "type": "console",
                "stream": "err",
                "delimiter": "\n"
            },
            "muted": {
                "type": "nil"
            }
        },
        "formatters": {
            "default": {
                "type": "colored-console"
            }
        },
        "loggers": {
            "default": {
                "emitter": "default",
                "formatter": "default",
                "level": "trace"
            },
            "core.render-pipeline.frame": {
                "emitter": "muted",
                "formatter": "default",
                "level": "trace"
            }
        }
    })json";

    const auto result = parser.populateRegistryFromPayload(payload, *registry);

    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_EQUAL_STRING("muted", registry->loggerOrDefault("core.render-pipeline.frame")->emitter.c_str());
    TEST_ASSERT_EQUAL_STRING("default", registry->loggerOrDefault("core.render-pipeline.frame")->formatter.c_str());
    TEST_ASSERT_EQUAL_STRING("ansi", registry->formatterOrDefault("default")->type.c_str());
}

void test_native_logger_config_parser_supports_inline_emitter_and_formatter_objects()
{
    auto registry = lumalink::logging::LoggerRegistry::create<NativeLoggerRegistry>();
    NativeLoggerConfigParser parser;

    const std::string payload = R"json({
        "loggers": {
            "core.inline": {
                "emitter": {
                    "type": "console",
                    "stream": "out",
                    "delimiter": "|"
                },
                "formatter": {
                    "type": "basic"
                },
                "level": "debug"
            }
        }
    })json";

    const auto result = parser.populateRegistryFromPayload(payload, *registry);

    TEST_ASSERT_TRUE(result.has_value());

    const auto loggerDefinition = registry->loggerOrDefault("core.inline");
    TEST_ASSERT_EQUAL_STRING("core.inline.inline-emitter", loggerDefinition->emitter.c_str());
    TEST_ASSERT_EQUAL_STRING("core.inline.inline-formatter", loggerDefinition->formatter.c_str());
    TEST_ASSERT_EQUAL(static_cast<int>(LogLevel::Debug), static_cast<int>(loggerDefinition->level));

    TEST_ASSERT_EQUAL_STRING("console", registry->emitterOrDefault(loggerDefinition->emitter)->type.c_str());
    TEST_ASSERT_EQUAL_STRING("|", registry->emitterOrDefault(loggerDefinition->emitter)->delimiter.c_str());
    TEST_ASSERT_EQUAL_STRING("basic", registry->formatterOrDefault(loggerDefinition->formatter)->type.c_str());
}

void test_native_logger_config_parser_uses_shared_console_mutex_and_per_file_mutexes()
{
    auto registry = lumalink::logging::LoggerRegistry::create<NativeLoggerRegistry>();
    NativeLoggerConfigParser parser;

    const std::string payload = R"json({
        "emitters": {
            "console-a": {
                "type": "console",
                "stream": "err"
            },
            "console-b": {
                "type": "console",
                "stream": "log"
            },
            "file-a": {
                "type": "file",
                "path": ".out/test-logger-a.log"
            },
            "file-b": {
                "type": "file",
                "path": ".out/test-logger-a.log"
            },
            "file-c": {
                "type": "file",
                "path": ".out/test-logger-c.log"
            }
        }
    })json";

    const auto result = parser.populateRegistryFromPayload(payload, *registry);

    TEST_ASSERT_TRUE(result.has_value());

    const auto* consoleA = static_cast<const StreamEmitterDefinition*>(registry->emitterOrDefault("console-a").get());
    const auto* consoleB = static_cast<const StreamEmitterDefinition*>(registry->emitterOrDefault("console-b").get());
    const auto* fileA = static_cast<const StreamEmitterDefinition*>(registry->emitterOrDefault("file-a").get());
    const auto* fileB = static_cast<const StreamEmitterDefinition*>(registry->emitterOrDefault("file-b").get());
    const auto* fileC = static_cast<const StreamEmitterDefinition*>(registry->emitterOrDefault("file-c").get());

    TEST_ASSERT_NOT_NULL(consoleA);
    TEST_ASSERT_NOT_NULL(consoleB);
    TEST_ASSERT_NOT_NULL(fileA);
    TEST_ASSERT_NOT_NULL(fileB);
    TEST_ASSERT_NOT_NULL(fileC);

    if (consoleA->streamMutex.get() != consoleB->streamMutex.get())
    {
        TEST_FAIL_MESSAGE("console emitters should share one mutex");
    }

    if (fileA->streamMutex.get() != fileB->streamMutex.get())
    {
        TEST_FAIL_MESSAGE("same file path should reuse one mutex");
    }

    if (fileA->streamMutex.get() == fileC->streamMutex.get())
    {
        TEST_FAIL_MESSAGE("different file paths should not reuse one mutex");
    }

    if (consoleB->stream.get() != &std::clog)
    {
        TEST_FAIL_MESSAGE("log console stream should map to std::clog");
    }
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_nil_log_sink_does_not_invoke_record_sink);
    RUN_TEST(test_logger_applies_explicit_source_to_formatted_messages);
    RUN_TEST(test_logger_accepts_deferred_message_factory);
    RUN_TEST(test_parse_log_level_returns_info_for_unknown_values);
    RUN_TEST(test_basic_formatter_formats_level_source_and_message);
    RUN_TEST(test_logger_registry_prevents_removing_default_named_entries);
    RUN_TEST(test_registry_logger_factory_falls_back_to_default_emitter_and_formatter);
    RUN_TEST(test_registry_logger_factory_keeps_configured_named_route_after_registry_removal);
    RUN_TEST(test_registry_logger_factory_uses_empty_formatter_for_nil_emitters);
    RUN_TEST(test_native_logger_config_parser_populates_shared_named_definitions);
    RUN_TEST(test_native_logger_config_parser_supports_inline_emitter_and_formatter_objects);
    RUN_TEST(test_native_logger_config_parser_uses_shared_console_mutex_and_per_file_mutexes);
    return UNITY_END();
}

int run_test_a8_logger()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}